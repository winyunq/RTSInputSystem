// Copyright 2026 Winy unq All Rights Reserved.
#pragma once

#include "Subsystems/MassBattleSubsystem.h"
#include "Tasks/MassBattleBPTaskAgentsChaseAttack.h"
#include "Tasks/MassBattleBPTaskAgentsMoveTo.h"
#include "RTSAgentOrderTasks.generated.h"

struct FChase;
struct FEntityFlagFragment;
struct FLocating;
struct FMove;
struct FMoving;
struct FNavigating;
struct FTracing;
class UMassAPISubsystem;

struct FRTSAgentOrderLifetime
{
	TArray<FEntityHandle> Failed;
	int32 Remaining = 0;
	bool bEnded = false;
};

UCLASS()
class RTSINPUTSYSTEM_API URTSAgentsMoveToTask final : public UMassBattleBPTaskAgentsMoveTo
{
	GENERATED_BODY()

public:
	static URTSAgentsMoveToTask* Create(
		UObject* WorldContext, const TArray<FEntityHandle>& Agents, FMBMoveGoal Goal,
		const FMBMoveNavigation& Navigation, FMBMoveFailCondition Fail, bool bCanInterrupt);
	virtual void Activate() override;

private:
	friend class URTSAgentOrderState;
	TArray<FEntityHandle> AgentsToStart;
	TArray<FVector> Goals;
	FRTSAgentOrderLifetime Lifetime;
	FMBMoveFailCondition FailCondition;
	bool bCanInterrupt = false;
};

UCLASS()
class RTSINPUTSYSTEM_API URTSAgentsChaseAttackTask final : public UMassBattleBPTaskAgentsChaseAttack
{
	GENERATED_BODY()

public:
	static URTSAgentsChaseAttackTask* Create(
		UObject* WorldContext, const TArray<FEntityHandle>& Agents, FEntityHandle Target,
		bool bCanInterrupt);
	virtual void Activate() override;

private:
	friend class URTSAgentOrderState;
	TArray<FEntityHandle> AgentsToStart;
	FEntityHandle Target;
	FRTSAgentOrderLifetime Lifetime;
	bool bCanInterrupt = false;
};

enum class ERTSAgentOrderResult : uint8
{
	Success,
	Fail,
	Interrupt,
	Transfer
};

struct FRTSAgentOrder
{
	FVector Goal = FVector::ZeroVector;
	UObject* Task = nullptr;
	uint32 TaskID = 0;
	float StuckSeconds = 0.0f;
	bool bChase = false;
	bool bInterrupted = false;
	bool bResolving = false;
};

struct FRTSAgentOrderEvent
{
	FEntityHandle Entity;
	UObject* Task = nullptr;
	uint32 TaskID = 0;
	int32 UniqueID = 0;
	ERTSAgentOrderResult Result = ERTSAgentOrderResult::Success;
	bool bChase = false;
	bool bDetached = false;
};

/** Owns the project tasks' per-unit state while the existing move processors run them. */
UCLASS()
class RTSINPUTSYSTEM_API URTSAgentOrderState final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	static void Stop(UObject* WorldContext, const TArray<FEntityHandle>& Entities);

	void UpdateMovement(
		UMassAPISubsystem& Mass, FEntityHandle Entity, int32 UniqueID,
		FEntityFlagFragment& Flags, const FLocating& Locating, const FMove& Move,
		FMoving& Moving, FNavigating& Navigating, const FChase& Chase, FTracing& Tracing,
		float DeltaTime);
	void Publish(UMassBattleSubsystem& Battle, UMassAPISubsystem& Mass);

private:
	friend class URTSAgentsMoveToTask;
	friend class URTSAgentsChaseAttackTask;

	void Claim(FEntityHandle Entity, int32 UniqueID, const FRTSAgentOrder& Order);
	void QueueResult(FEntityHandle Entity, int32 UniqueID, FRTSAgentOrder& Order,
		ERTSAgentOrderResult Result);
	void Resolve(TArray<FRTSAgentOrderEvent> Results);
	void Finish(URTSAgentsMoveToTask& Task);
	void Finish(URTSAgentsChaseAttackTask& Task);

	TMap<FEntityHandle, FRTSAgentOrder> ActiveOrders;
	FParallelGatherer<FRTSAgentOrderEvent> Events;
};
