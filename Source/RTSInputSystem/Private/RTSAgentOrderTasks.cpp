// Copyright 2026 Winy unq All Rights Reserved.
#include "RTSAgentOrderTasks.h"

#include "Fragments/Behavior.h"
#include "Fragments/Chase.h"
#include "Fragments/Determinism.h"
#include "Fragments/Health.h"
#include "Fragments/MainType.h"
#include "RTSAgentOrderFlags.h"
#include "Fragments/Move.h"
#include "Fragments/Navigation.h"
#include "Fragments/Return.h"
#include "Fragments/Trace.h"
#include "Fragments/Transform.h"
#include "FuncLibs/MassBattleFuncLib.h"
#include "MassAPISubsystem.h"
#include "Subsystems/MassBattleNetworkSubsystem.h"

namespace
{
const FLocating* GetLiveChaseTarget(UMassAPISubsystem& Mass, FEntityHandle Target)
{
	if (!Mass.IsValid(Target) || !Mass.HasTag<FAgentTag>(Target)
		|| !Mass.HasFlag(Target, ActivatedFlag) || Mass.HasFlag(Target, DyingFlag))
	{
		return nullptr;
	}

	const FHealth* Health = Mass.GetFragmentPtr<FHealth>(Target);
	return Health && Health->Current > 0.0f ? Mass.GetFragmentPtr<FLocating>(Target) : nullptr;
}

void ReleaseMove(FEntityFlagFragment& Flags, FMoving& Moving, FNavigating& Navigating)
{
	Flags.ClearFlag(AStarMovingToFlag);
	Flags.ClearFlag(BPTaskMoveToFlag);
	Moving.ActiveMoveToTaskID = 0;
	Moving.bMoveToLocked = false;
	Moving.bMoveToSuspended = false;
	Navigating.RequestedNavMode = ENavMode::None;
}

void ReleaseChase(FEntityFlagFragment& Flags, FTracing& Tracing)
{
	Flags.ClearFlag(BPTaskChaseAttackFlag);
	Tracing.ActiveChaseAttackTaskID = 0;
	Tracing.LockedTarget = FEntityHandle();
	Tracing.bChaseAttackInterruptible = false;
}

struct FOrderEventBatch
{
	TArray<FEntityHandle> Success;
	TArray<FEntityHandle> Failed;
	TArray<FEntityHandle> Interrupted;
	TArray<FEntityHandle> Transferred;
};

template <class TTask>
void BroadcastResults(TTask& Task, FRTSAgentOrderLifetime& Lifetime, const FOrderEventBatch& Batch)
{
	Lifetime.Remaining -= Batch.Success.Num() + Batch.Failed.Num() + Batch.Transferred.Num();
	check(Lifetime.Remaining >= 0);
	Lifetime.Failed.Append(Batch.Failed);

	if (!Batch.Success.IsEmpty()) Task.OnAgentSuccess.Broadcast(Batch.Success);
	if (!Batch.Failed.IsEmpty()) Task.OnAgentFail.Broadcast(Batch.Failed);
	if (!Batch.Interrupted.IsEmpty()) Task.OnAgentInterrupt.Broadcast(Batch.Interrupted);
	if (!Batch.Transferred.IsEmpty()) Task.OnAgentTransfer.Broadcast(Batch.Transferred);
}
}

URTSAgentsMoveToTask* URTSAgentsMoveToTask::Create(
	UObject* WorldContext, const TArray<FEntityHandle>& Agents, FMBMoveGoal Goal,
	const FMBMoveNavigation& Navigation, FMBMoveFailCondition Fail, bool bAllowInterrupt)
{
	UMassBattleSubsystem* Battle = UMassBattleSubsystem::GetPtr(WorldContext);
	if (!Battle || UMassBattleNetworkSubsystem::IsOffLockstep(WorldContext)
		|| Goal.GoalType != EMBMoveGoalType::Location || Navigation.Mode != ENavMode::Direct)
	{
		return nullptr;
	}

	URTSAgentsMoveToTask* Task = NewObject<URTSAgentsMoveToTask>(Battle);
	// Initialize the inherited task ID and registration, without activating the native polling path.
	FAgentTaskSnapshotRecord Identity;
	Identity.MyTaskID = Battle->AllocMoveToTaskID();
	Identity.NavigationMode = static_cast<int32>(ENavMode::Direct);
	Identity.bCanInterrupt = bAllowInterrupt;
	Identity.FailConditions = Fail;
	Task->RestoreFromSnapshot(Battle, Identity);
	Task->AgentsToStart = Agents;
	Task->Goals = MoveTemp(Goal.Locations);
	Task->FailCondition = Fail;
	Task->bCanInterrupt = bAllowInterrupt;
	Task->RegisterWithGameInstance(WorldContext);
	return Task;
}

void URTSAgentsMoveToTask::Activate()
{
	if (Lifetime.bEnded || Lifetime.Remaining != 0) return;

	UMassBattleSubsystem& Battle = *GetTypedOuter<UMassBattleSubsystem>();
	UMassAPISubsystem& Mass = UMassAPISubsystem::GetRef(&Battle);
	URTSAgentOrderState& Orders = *Battle.GetWorld()->GetSubsystem<URTSAgentOrderState>();

	TArray<FEntityHandle> Started;
	const int32 Count = FMath::Min(AgentsToStart.Num(), Goals.Num());
	Started.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FEntityHandle Entity = AgentsToStart[Index];
		if (!Mass.IsValid(Entity) || Mass.HasFlag(Entity, ::DyingFlag))
		{
			Lifetime.Failed.Add(Entity);
			continue;
		}

		FMoving* Moving = Mass.GetFragmentPtr<FMoving>(Entity);
		FNavigating* Navigating = Mass.GetFragmentPtr<FNavigating>(Entity);
		FTracing* Tracing = Mass.GetFragmentPtr<FTracing>(Entity);
		FEntityFlagFragment* Flags = Mass.GetFragmentPtr<FEntityFlagFragment>(Entity);
		const FDeterminism* Det = Mass.GetFragmentPtr<FDeterminism>(Entity);
		if (!Moving || !Navigating || !Tracing || !Flags || !Det)
		{
			Lifetime.Failed.Add(Entity);
			continue;
		}

		if (FBehaving* Behaving = Mass.GetFragmentPtr<FBehaving>(Entity))
		{
			Behaving->ActiveBehavior = EBehaviorState::Idle;
			Behaving->RequestedBehavior = EBehaviorState::Idle;
			Behaving->bHasSwitchRequest = false;
		}
		if (FReturning* Returning = Mass.GetFragmentPtr<FReturning>(Entity)) Returning->Reset();
		Flags->ClearFlag(::ReturningFlag);
		Flags->ClearFlag(::SleepingFlag);
		Flags->ClearFlag(::PatrollingFlag);
		Flags->ClearFlag(::ChasingFlag);
		Flags->ClearFlag(::AttackingFlag);
		ReleaseChase(*Flags, *Tracing);
		Tracing->ClearTarget();

		Flags->SetFlag(::AStarMovingToFlag);
		Flags->SetFlag(::BPTaskMoveToFlag);
		Moving->ActiveMoveToTaskID = GetTaskID();
		Moving->bMoveToLocked = !bCanInterrupt;
		Moving->bMoveToSuspended = false;
		Moving->Goal = Goals[Index];
		Moving->bMovingToGoal = true;
		Moving->MoveState = EMoveState::None;
		Navigating->RequestedNavMode = ENavMode::Direct;
		Navigating->TimeLeft = 0.0f;

		FRTSAgentOrder Order;
		Order.Goal = Goals[Index];
		Order.Task = this;
		Order.TaskID = GetTaskID();
		Orders.Claim(Entity, Det->UniqueID, Order);
		Started.Add(Entity);
	}
	AgentsToStart.Empty();
	Goals.Empty();
	Lifetime.Remaining = Started.Num();

	if (Lifetime.Remaining != 0) OnTaskStart.Broadcast(Started);
	else Orders.Finish(*this);
}

URTSAgentsChaseAttackTask* URTSAgentsChaseAttackTask::Create(
	UObject* WorldContext, const TArray<FEntityHandle>& Agents, FEntityHandle InTarget,
	bool bAllowInterrupt)
{
	UMassBattleSubsystem* Battle = UMassBattleSubsystem::GetPtr(WorldContext);
	if (!Battle || UMassBattleNetworkSubsystem::IsOffLockstep(WorldContext)) return nullptr;

	URTSAgentsChaseAttackTask* Task = NewObject<URTSAgentsChaseAttackTask>(Battle);
	FAgentTaskSnapshotRecord Identity;
	Identity.MyTaskID = Battle->AllocChaseAttackTaskID();
	Identity.bBehaviorsCanInterrupt = bAllowInterrupt;
	Task->RestoreFromSnapshot(Battle, Identity);
	Task->AgentsToStart = Agents;
	Task->Target = InTarget;
	Task->bCanInterrupt = bAllowInterrupt;
	Task->RegisterWithGameInstance(WorldContext);
	return Task;
}

void URTSAgentsChaseAttackTask::Activate()
{
	if (Lifetime.bEnded || Lifetime.Remaining != 0) return;

	UMassBattleSubsystem& Battle = *GetTypedOuter<UMassBattleSubsystem>();
	UMassAPISubsystem& Mass = UMassAPISubsystem::GetRef(&Battle);
	URTSAgentOrderState& Orders = *Battle.GetWorld()->GetSubsystem<URTSAgentOrderState>();
	const FLocating* TargetLocation = GetLiveChaseTarget(Mass, Target);
	if (!TargetLocation)
	{
		Lifetime.Failed = MoveTemp(AgentsToStart);
		Orders.Finish(*this);
		return;
	}

	TArray<FEntityHandle> Started;
	Started.Reserve(AgentsToStart.Num());
	for (const FEntityHandle Entity : AgentsToStart)
	{
		if (Entity == Target || !Mass.IsValid(Entity) || Mass.HasFlag(Entity, ::DyingFlag))
		{
			Lifetime.Failed.Add(Entity);
			continue;
		}

		FMoving* Moving = Mass.GetFragmentPtr<FMoving>(Entity);
		FTracing* Tracing = Mass.GetFragmentPtr<FTracing>(Entity);
		FEntityFlagFragment* Flags = Mass.GetFragmentPtr<FEntityFlagFragment>(Entity);
		const FDeterminism* Det = Mass.GetFragmentPtr<FDeterminism>(Entity);
		const FTrace* Trace = Mass.GetFragmentPtr<FTrace>(Entity);
		if (!Moving || !Tracing || !Flags || !Det || !Trace
			|| !Mass.MatchQuery(Target, Trace->Query.ToEntityQuery()))
		{
			Lifetime.Failed.Add(Entity);
			continue;
		}

		Flags->ClearFlag(::BPTaskMoveToFlag);
		Moving->ActiveMoveToTaskID = 0;
		Moving->bMoveToLocked = false;
		Moving->bMoveToSuspended = false;
		Flags->ClearFlag(::SleepingFlag);
		Flags->ClearFlag(::PatrollingFlag);
		Flags->SetFlag(::BPTaskChaseAttackFlag);
		Tracing->ActiveChaseAttackTaskID = GetTaskID();
		Tracing->LockedTarget = Target;
		Tracing->bLostTargetRetraceTriggered = false;
		Tracing->bChaseAttackInterruptible = bCanInterrupt;
		Tracing->WriteTarget(Target, FVector(TargetLocation->Location));
		Tracing->bTraceResultValid = true;

		FRTSAgentOrder Order;
		Order.Task = this;
		Order.TaskID = GetTaskID();
		Order.bChase = true;
		Orders.Claim(Entity, Det->UniqueID, Order);
		Started.Add(Entity);
	}
	AgentsToStart.Empty();
	Lifetime.Remaining = Started.Num();

	if (Lifetime.Remaining != 0) OnTaskStart.Broadcast(Started);
	else Orders.Finish(*this);
}

void URTSAgentOrderState::Claim(FEntityHandle Entity, int32 UniqueID, const FRTSAgentOrder& Order)
{
	if (FRTSAgentOrder* Old = ActiveOrders.Find(Entity))
	{
		if (Old->Task == Order.Task) return;
		if (!Old->bResolving) QueueResult(Entity, UniqueID, *Old, ERTSAgentOrderResult::Transfer);
	}
	ActiveOrders.Add(Entity, Order);
}

void URTSAgentOrderState::Stop(UObject* WorldContext, const TArray<FEntityHandle>& Entities)
{
	UMassBattleFuncLib::StopAgentsAllMovement(WorldContext, Entities);
	UMassBattleSubsystem* Battle = UMassBattleSubsystem::GetPtr(WorldContext);
	UMassAPISubsystem* Mass = UMassAPISubsystem::GetPtr(WorldContext);
	if (!Battle || !Mass) return;

	URTSAgentOrderState& Orders = *Battle->GetWorld()->GetSubsystem<URTSAgentOrderState>();
	for (const FEntityHandle Entity : Entities)
	{
		FRTSAgentOrder* Order = Orders.ActiveOrders.Find(Entity);
		if (Order && !Order->bChase && !Order->bResolving)
		{
			const FDeterminism* Det = Mass->GetFragmentPtr<FDeterminism>(Entity);
			Orders.QueueResult(Entity, Det ? Det->UniqueID : INDEX_NONE, *Order,
				ERTSAgentOrderResult::Transfer);
		}
	}
}

void URTSAgentOrderState::QueueResult(
	FEntityHandle Entity, int32 UniqueID, FRTSAgentOrder& Order, ERTSAgentOrderResult Result)
{
	Order.bResolving = Result != ERTSAgentOrderResult::Interrupt;
	Events.GetThreadBuffer().Add({ Entity, Order.Task, Order.TaskID, UniqueID, Result, Order.bChase });
}

void URTSAgentOrderState::UpdateMovement(
	UMassAPISubsystem& Mass, FEntityHandle Entity, int32 UniqueID,
	FEntityFlagFragment& Flags, const FLocating& Locating, const FMove& Move,
	FMoving& Moving, FNavigating& Navigating, const FChase& Chase, FTracing& Tracing,
	float DeltaTime)
{
	FRTSAgentOrder* Order = ActiveOrders.Find(Entity);
	if (!Order || Order->bResolving) return;

	const uint32 CurrentTaskID = Order->bChase ? Tracing.ActiveChaseAttackTaskID : Moving.ActiveMoveToTaskID;
	if (CurrentTaskID != Order->TaskID)
	{
		QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Transfer);
		return;
	}
	if (Flags.HasFlag(DyingFlag) || Flags.HasFlag(PendingDestroyFlag))
	{
		if (Order->bChase) ReleaseChase(Flags, Tracing);
		else ReleaseMove(Flags, Moving, Navigating);
		QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Fail);
		return;
	}

	const FVector Location = Locating.Location;
	if (Order->bChase)
	{
		const auto& Task = *static_cast<URTSAgentsChaseAttackTask*>(Order->Task);
		const FLocating* TargetLocation = GetLiveChaseTarget(Mass, Task.Target);
		if (!TargetLocation)
		{
			ReleaseChase(Flags, Tracing);
			QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Success);
			return;
		}

		const FVector TargetPosition = TargetLocation->PreLocation;
		if (Task.bCanInterrupt)
		{
			const bool bUseFallback = !Tracing.bTraceResultValid || Mass.HasFlag(Tracing.TraceResult, DyingFlag);
			if (bUseFallback)
			{
				Tracing.WriteTarget(Task.Target, TargetPosition);
				Tracing.bTraceResultValid = true;
			}

			const bool bInterrupted = !bUseFallback && Tracing.TraceResult != Task.Target;
			if (bInterrupted && !Order->bInterrupted)
			{
				QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Interrupt);
			}
			Order->bInterrupted = bInterrupted;
		}
		else if (Chase.MaxChaseDistance > 0.0f
			&& FVector::DistSquared2D(Location, TargetPosition) > FMath::Square(Chase.MaxChaseDistance))
		{
			ReleaseChase(Flags, Tracing);
			QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Fail);
			return;
		}

		const FVector LastTarget = Tracing.LastKnownTargetLocation;
		if (Chase.AcceptanceRadius > 0.0f && !LastTarget.IsZero()
			&& FVector::DistSquared2D(Location, LastTarget) <= FMath::Square(Chase.AcceptanceRadius))
		{
			ReleaseChase(Flags, Tracing);
			QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Success);
		}
		return;
	}

	const auto& Task = *static_cast<URTSAgentsMoveToTask*>(Order->Task);
	if (Task.bCanInterrupt)
	{
		const bool bHasBehavior = Flags.HasFlag(SleepingFlag) || Flags.HasFlag(PatrollingFlag)
			|| Flags.HasFlag(ChasingFlag) || Flags.HasFlag(AttackingFlag);
		if (bHasBehavior)
		{
			if (!Moving.bMoveToSuspended)
			{
				Moving.bMoveToSuspended = true;
				Flags.ClearFlag(AStarMovingToFlag);
				Order->StuckSeconds = 0.0f;
				QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Interrupt);
			}
			return;
		}
		if (Moving.bMoveToSuspended)
		{
			Moving.bMoveToSuspended = false;
			Flags.SetFlag(AStarMovingToFlag);
			Moving.Goal = Order->Goal;
			Moving.bMovingToGoal = true;
			Moving.MoveState = EMoveState::None;
			Navigating.RequestedNavMode = ENavMode::Direct;
			Navigating.TimeLeft = 0.0f;
		}
	}

	const FVector Offset = Location - Order->Goal;
	const float DistanceXY = Offset.SizeSquared2D();
	const float Distance = Move.Z.bCanFly ? DistanceXY : DistanceXY + FMath::Square(Offset.Z);
	if (Moving.MoveState == EMoveState::Arrived
		|| Distance <= FMath::Square(Move.XY.AcceptanceRadius))
	{
		ReleaseMove(Flags, Moving, Navigating);
		QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Success);
		return;
	}

	const FMBMoveFailCondition& Fail = Task.FailCondition;
	if (Fail.StuckTimeLimit <= 0.0f) return;
	if (Moving.AverageSpeed >= Fail.StuckVelocityThreshold)
	{
		Order->StuckSeconds = 0.0f;
		return;
	}

	Order->StuckSeconds += DeltaTime;
	if (Order->StuckSeconds >= Fail.StuckTimeLimit && DistanceXY <= FMath::Square(Fail.FailRadius))
	{
		ReleaseMove(Flags, Moving, Navigating);
		Moving.Goal = Location;
		Moving.MoveState = EMoveState::Arrived;
		QueueResult(Entity, UniqueID, *Order, ERTSAgentOrderResult::Fail);
	}
}

void URTSAgentOrderState::Deinitialize()
{
	TSet<UObject*> PendingTasks;
	for (const TPair<FEntityHandle, FRTSAgentOrder>& Pair : ActiveOrders)
	{
		if (IsValid(Pair.Value.Task))
		{
			PendingTasks.Add(Pair.Value.Task);
		}
	}
	ActiveOrders.Reset();
	Events.Reset();
	for (UObject* TaskObj : PendingTasks)
	{
		if (URTSAgentsMoveToTask* MoveTask = Cast<URTSAgentsMoveToTask>(TaskObj))
		{
			if (!MoveTask->Lifetime.bEnded)
			{
				MoveTask->Lifetime.bEnded = true;
				MoveTask->SetReadyToDestroy();
			}
		}
		else if (URTSAgentsChaseAttackTask* ChaseTask = Cast<URTSAgentsChaseAttackTask>(TaskObj))
		{
			if (!ChaseTask->Lifetime.bEnded)
			{
				ChaseTask->Lifetime.bEnded = true;
				ChaseTask->SetReadyToDestroy();
			}
		}
	}
	Super::Deinitialize();
}

void URTSAgentOrderState::Publish(UMassBattleSubsystem& Battle, UMassAPISubsystem& Mass)
{
	// 清理未触发 UpdateMovement 就已销毁的 Mass 实体，避免对应的 URTSAgentsMoveToTask
	// 因 Lifetime.Remaining 永不归零而泄漏并触发 GlobalAsyncActionCount <= MaxActionCount。
	for (auto& Pair : ActiveOrders)
	{
		if (!Pair.Value.bResolving && !Mass.IsValid(Pair.Key))
		{
			QueueResult(Pair.Key, INDEX_NONE, Pair.Value, ERTSAgentOrderResult::Fail);
		}
	}

	Events.Merge();
	if (Events.Items.IsEmpty()) return;

	TArray<FRTSAgentOrderEvent> Results = MoveTemp(Events.Items);
	Events.Reset();
	if (Battle.bDeterministic)
	{
		Results.StableSort([](const FRTSAgentOrderEvent& A, const FRTSAgentOrderEvent& B)
		{
			if (A.bChase != B.bChase) return A.bChase < B.bChase;
			if (A.TaskID != B.TaskID) return A.TaskID < B.TaskID;
			return A.UniqueID < B.UniqueID;
		});
	}

	Mass.Defer().PushCommand<FMassDeferredSetCommand>(
		[State = TWeakObjectPtr<URTSAgentOrderState>(this),
			WeakBattle = TWeakObjectPtr<UMassBattleSubsystem>(&Battle),
			Results = MoveTemp(Results)](FMassEntityManager&) mutable
		{
			if (UMassBattleSubsystem* CurrentBattle = WeakBattle.Get())
			{
				CurrentBattle->ExecuteOrDeferToLogicFrame([State, Results = MoveTemp(Results)]() mutable
				{
					if (URTSAgentOrderState* Orders = State.Get()) Orders->Resolve(MoveTemp(Results));
				});
			}
		});
}

void URTSAgentOrderState::Resolve(TArray<FRTSAgentOrderEvent> Results)
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("RTSAgentOrder_Resolve");
	TMap<UObject*, int32> TaskIndices;
	TArray<TPair<FRTSAgentOrderEvent, FOrderEventBatch>> Batches;
	for (const FRTSAgentOrderEvent& Event : Results)
	{
		FRTSAgentOrder* Active = ActiveOrders.Find(Event.Entity);
		const bool bSameTask = Active && Active->Task == Event.Task;
		if (Event.Result == ERTSAgentOrderResult::Interrupt && !bSameTask) continue;
		if (bSameTask && Event.Result != ERTSAgentOrderResult::Interrupt)
		{
			ActiveOrders.Remove(Event.Entity);
		}

		int32* BatchIndex = TaskIndices.Find(Event.Task);
		if (!BatchIndex)
		{
			BatchIndex = &TaskIndices.Add(Event.Task, Batches.Num());
			Batches.Emplace(Event, FOrderEventBatch());
		}
		FOrderEventBatch& Batch = Batches[*BatchIndex].Value;
		switch (Event.Result)
		{
		case ERTSAgentOrderResult::Success: Batch.Success.Add(Event.Entity); break;
		case ERTSAgentOrderResult::Fail: Batch.Failed.Add(Event.Entity); break;
		case ERTSAgentOrderResult::Interrupt: Batch.Interrupted.Add(Event.Entity); break;
		case ERTSAgentOrderResult::Transfer: Batch.Transferred.Add(Event.Entity); break;
		}
	}

	for (auto& Batch : Batches)
	{
		if (Batch.Key.bChase)
		{
			auto& Task = *static_cast<URTSAgentsChaseAttackTask*>(Batch.Key.Task);
			BroadcastResults(Task, Task.Lifetime, Batch.Value);
			if (Task.Lifetime.Remaining == 0) Finish(Task);
		}
		else
		{
			auto& Task = *static_cast<URTSAgentsMoveToTask*>(Batch.Key.Task);
			BroadcastResults(Task, Task.Lifetime, Batch.Value);
			if (Task.Lifetime.Remaining == 0) Finish(Task);
		}
	}
}

void URTSAgentOrderState::Finish(URTSAgentsMoveToTask& Task)
{
	check(!Task.Lifetime.bEnded);
	Task.Lifetime.bEnded = true;
	Task.OnTaskEnd.Broadcast(Task.Lifetime.Failed);
	Task.GetTypedOuter<UMassBattleSubsystem>()->UnregisterTask(&Task);
	Task.SetReadyToDestroy();
}

void URTSAgentOrderState::Finish(URTSAgentsChaseAttackTask& Task)
{
	check(!Task.Lifetime.bEnded);
	Task.Lifetime.bEnded = true;
	Task.OnTaskEnd.Broadcast(Task.Lifetime.Failed);
	Task.GetTypedOuter<UMassBattleSubsystem>()->UnregisterTask(&Task);
	Task.SetReadyToDestroy();
}
