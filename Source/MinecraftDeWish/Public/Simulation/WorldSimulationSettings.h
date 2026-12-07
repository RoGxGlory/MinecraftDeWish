#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "WorldSimulationSettings.generated.h"

/** Data-driven fixed-step, budget, and shadow-comparison settings. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="World Simulation"))
class MINECRAFTDEWISH_API UWorldSimulationSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Authoritative fixed simulation frequency. */
	UPROPERTY(Config, EditAnywhere, Category="Clock", meta=(ClampMin="1.0", ClampMax="120.0"))
	double FixedStepHz = 20.0;

	/** Maximum fixed steps executed during one rendered frame. */
	UPROPERTY(Config, EditAnywhere, Category="Clock", meta=(ClampMin="1", ClampMax="16"))
	int32 MaxCatchUpStepsPerFrame = 4;

	/** Maximum wall time retained in the catch-up accumulator. */
	UPROPERTY(Config, EditAnywhere, Category="Clock", meta=(ClampMin="0.05", ClampMax="2.0"))
	double MaxAccumulatedSeconds = 0.25;

	/** Maximum shadow events drained during one fixed step. */
	UPROPERTY(Config, EditAnywhere, Category="Scheduler", meta=(ClampMin="1", ClampMax="4096"))
	int32 MaxShadowWorkPerStep = 64;

	/** Run expected-cadence probes without calling gameplay code. */
	UPROPERTY(Config, EditAnywhere, Category="Shadow")
	bool bEnableShadowScheduler = true;

	UPROPERTY(Config, EditAnywhere, Category="Shadow|Periods", meta=(ClampMin="1"))
	int32 WorldStreamingPeriodTicks = 1;

	UPROPERTY(Config, EditAnywhere, Category="Shadow|Periods", meta=(ClampMin="1"))
	int32 DayNightPeriodTicks = 2;

	UPROPERTY(Config, EditAnywhere, Category="Shadow|Periods", meta=(ClampMin="1"))
	int32 PlayerVitalsPeriodTicks = 5;

	UPROPERTY(Config, EditAnywhere, Category="Shadow|Periods", meta=(ClampMin="1"))
	int32 MobSpawnerPeriodTicks = 10;

	UPROPERTY(Config, EditAnywhere, Category="Shadow|Periods", meta=(ClampMin="1"))
	int32 MobUpdatePeriodTicks = 2;

	UPROPERTY(Config, EditAnywhere, Category="Shadow|Periods", meta=(ClampMin="1"))
	int32 MobSunlightPeriodTicks = 20;
};
