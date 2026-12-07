#pragma once

#include "CoreMinimal.h"
#include "MobTypes.h"

/** One goal offered to the scheduler for the current decision tick. */
struct MINECRAFTDEWISH_API FMobGoalCandidate
{
	EMobAIState Goal = EMobAIState::Idle;
	int32 Priority = 0;

	/** Whether a higher-priority goal may interrupt this one while it remains valid. */
	bool bInterruptible = true;
};

/**
 * Small deterministic goal arbiter.
 *
 * The highest-priority valid candidate wins. Equal priorities keep the current goal to avoid
 * oscillation. A non-interruptible goal only yields when its own candidate disappears.
 */
class MINECRAFTDEWISH_API FMobGoalScheduler
{
public:
	void Reset(EMobAIState InitialGoal = EMobAIState::Idle);

	/** Advance time and return the goal selected for this tick. */
	EMobAIState Evaluate(const TArray<FMobGoalCandidate>& Candidates, float DeltaTime);

	EMobAIState GetCurrentGoal() const { return CurrentGoal; }
	int32 GetCurrentPriority() const { return CurrentPriority; }
	float GetTimeInGoal() const { return TimeInGoal; }
	uint64 GetSwitchCount() const { return SwitchCount; }

private:
	void SwitchTo(const FMobGoalCandidate& Candidate);

	EMobAIState CurrentGoal = EMobAIState::Idle;
	int32 CurrentPriority = 0;
	bool bCurrentInterruptible = true;
	float TimeInGoal = 0.0f;
	uint64 SwitchCount = 0;
};
