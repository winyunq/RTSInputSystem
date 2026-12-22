// Copyright 2026 Winy unq All Rights Reserved.
#pragma once

#include "MassBattleStructs.h"

namespace
{
constexpr EEntityFlags ActivatedFlag = static_cast<EEntityFlags>(EBattleFlags::Activated);
constexpr EEntityFlags DyingFlag = static_cast<EEntityFlags>(EBattleFlags::Dying);
constexpr EEntityFlags PendingDestroyFlag = static_cast<EEntityFlags>(EBattleFlags::PendingDestroy);
constexpr EEntityFlags ReturningFlag = static_cast<EEntityFlags>(EBattleFlags::Returning);
constexpr EEntityFlags SleepingFlag = static_cast<EEntityFlags>(EBattleFlags::Sleeping);
constexpr EEntityFlags PatrollingFlag = static_cast<EEntityFlags>(EBattleFlags::Patrolling);
constexpr EEntityFlags ChasingFlag = static_cast<EEntityFlags>(EBattleFlags::Chasing);
constexpr EEntityFlags AttackingFlag = static_cast<EEntityFlags>(EBattleFlags::Attacking);
constexpr EEntityFlags AStarMovingToFlag = static_cast<EEntityFlags>(EBattleFlags::AStarMovingTo);
constexpr EEntityFlags BPTaskMoveToFlag = static_cast<EEntityFlags>(EBattleFlags::BPTask_MoveTo);
constexpr EEntityFlags BPTaskChaseAttackFlag = static_cast<EEntityFlags>(EBattleFlags::BPTask_ChaseAttack);
}
