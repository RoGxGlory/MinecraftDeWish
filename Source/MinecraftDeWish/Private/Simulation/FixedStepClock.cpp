#include "Simulation/FixedStepClock.h"

#include <cmath>

FFixedStepClock::FFixedStepClock(const FFixedStepClockConfig& InConfig)
{
	Configure(InConfig);
}

void FFixedStepClock::Configure(const FFixedStepClockConfig& InConfig)
{
	Config.FixedStepSeconds = FMath::Max(InConfig.FixedStepSeconds, UE_DOUBLE_SMALL_NUMBER);
	Config.MaxStepsPerFrame = FMath::Max(InConfig.MaxStepsPerFrame, 1);
	Config.MaxAccumulatedSeconds = FMath::Max(InConfig.MaxAccumulatedSeconds, Config.FixedStepSeconds);
	Reset();
}

void FFixedStepClock::Reset()
{
	AccumulatedSeconds = 0.0;
}

FFixedStepAdvanceResult FFixedStepClock::Advance(const double DeltaSeconds)
{
	FFixedStepAdvanceResult Result;
	if (!std::isfinite(DeltaSeconds) || DeltaSeconds <= 0.0)
	{
		Result.RemainingSeconds = AccumulatedSeconds;
		return Result;
	}

	const double UnclampedAccumulation = AccumulatedSeconds + DeltaSeconds;
	AccumulatedSeconds = FMath::Min(UnclampedAccumulation, Config.MaxAccumulatedSeconds);
	Result.DroppedSeconds = FMath::Max(0.0, UnclampedAccumulation - AccumulatedSeconds);

	const double BoundaryEpsilon = Config.FixedStepSeconds * 1.0e-9;
	const int32 DueSteps = FMath::FloorToInt((AccumulatedSeconds + BoundaryEpsilon) / Config.FixedStepSeconds);
	Result.StepsToRun = FMath::Min(DueSteps, Config.MaxStepsPerFrame);
	AccumulatedSeconds = FMath::Max(0.0, AccumulatedSeconds - Result.StepsToRun * Config.FixedStepSeconds);
	Result.RemainingSeconds = AccumulatedSeconds;
	return Result;
}
