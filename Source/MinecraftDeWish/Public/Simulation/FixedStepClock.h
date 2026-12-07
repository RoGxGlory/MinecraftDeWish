#pragma once

#include "CoreMinimal.h"
#include "Simulation/SimulationTypes.h"

/** Configuration for the pure fixed-step clock. */
struct MINECRAFTDEWISH_API FFixedStepClockConfig
{
	double FixedStepSeconds = 0.05;
	int32 MaxStepsPerFrame = 4;
	double MaxAccumulatedSeconds = 0.25;
};

/** Result of adding one rendered-frame delta to the fixed-step clock. */
struct MINECRAFTDEWISH_API FFixedStepAdvanceResult
{
	int32 StepsToRun = 0;
	double DroppedSeconds = 0.0;
	double RemainingSeconds = 0.0;
};

/**
 * Pure deterministic fixed-step accumulator.
 *
 * It advances no gameplay state itself. Callers execute StepsToRun authoritative steps and
 * retain the bounded remainder for later rendered frames.
 */
class MINECRAFTDEWISH_API FFixedStepClock
{
public:
	explicit FFixedStepClock(const FFixedStepClockConfig& InConfig = FFixedStepClockConfig());

	/** Replace the clock configuration and clear accumulated time. */
	void Configure(const FFixedStepClockConfig& InConfig);

	/** Clear accumulated time without changing configuration. */
	void Reset();

	/** Add frame time and return the bounded number of fixed steps due this frame. */
	FFixedStepAdvanceResult Advance(double DeltaSeconds);

	/** Current unconsumed wall-clock remainder. */
	double GetAccumulatedSeconds() const { return AccumulatedSeconds; }

	/** Active fixed-step duration. */
	double GetFixedStepSeconds() const { return Config.FixedStepSeconds; }

private:
	FFixedStepClockConfig Config;
	double AccumulatedSeconds = 0.0;
};
