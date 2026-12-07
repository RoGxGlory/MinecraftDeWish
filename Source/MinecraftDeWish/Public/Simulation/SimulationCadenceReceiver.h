#pragma once

#include "CoreMinimal.h"
#include "Simulation/SimulationTypes.h"
#include "UObject/Interface.h"
#include "SimulationCadenceReceiver.generated.h"

/**
 * UObject-side receiver for a cadence migrated to UWorldSimulationSubsystem.
 *
 * Calls happen on the Game Thread only. The scheduler itself stores no UObject pointer; it
 * publishes plain work identifiers, and the subsystem dispatches through this interface.
 */
UINTERFACE(MinimalAPI, NotBlueprintable)
class USimulationCadenceReceiver : public UInterface
{
	GENERATED_BODY()
};

class MINECRAFTDEWISH_API ISimulationCadenceReceiver
{
	GENERATED_BODY()

public:
	/** Advance one migrated cadence step. StepSeconds is the exact fixed-step duration. */
	virtual void HandleSimulationCadence(ELegacySimulationProbe Probe, double StepSeconds) = 0;
};
