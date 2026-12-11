#include "AI/MobGoalScheduler.h"

void FMobGoalScheduler::Reset(const EMobAIState InitialGoal)
{
	CurrentGoal = InitialGoal;
	CurrentPriority = 0;
	bCurrentInterruptible = true;
	TimeInGoal = 0.0f;
	SwitchCount = 0;
}

EMobAIState FMobGoalScheduler::Evaluate(
	const TArray<FMobGoalCandidate>& Candidates,
	const float DeltaTime)
{
	TimeInGoal += FMath::Max(DeltaTime, 0.0f);
	if (Candidates.IsEmpty())
	{
		return CurrentGoal;
	}

	const FMobGoalCandidate* Best = nullptr;
	const FMobGoalCandidate* Current = nullptr;
	for (const FMobGoalCandidate& Candidate : Candidates)
	{
		if (!Best || Candidate.Priority > Best->Priority)
		{
			Best = &Candidate;
		}
		if (Candidate.Goal == CurrentGoal)
		{
			Current = &Candidate;
		}
	}

	if (!Best)
	{
		return CurrentGoal;
	}

	if (!Current)
	{
		SwitchTo(*Best);
		return CurrentGoal;
	}

	CurrentPriority = Current->Priority;
	bCurrentInterruptible = Current->bInterruptible;

	if (Best->Goal != CurrentGoal
		&& Best->Priority > Current->Priority
		&& bCurrentInterruptible)
	{
		SwitchTo(*Best);
	}

	return CurrentGoal;
}

void FMobGoalScheduler::SwitchTo(const FMobGoalCandidate& Candidate)
{
	CurrentGoal = Candidate.Goal;
	CurrentPriority = Candidate.Priority;
	bCurrentInterruptible = Candidate.bInterruptible;
	TimeInGoal = 0.0f;
	++SwitchCount;
}
