#pragma once

#include "Containers/StaticArray.h"
#include "CoreMinimal.h"

/** Monotonically increasing authoritative simulation tick. */
using FSimulationTick = uint64;

/** Lower numeric values execute first within the same simulation tick. */
enum class ESimulationPriority : uint8
{
	Immediate = 0,
	High = 1,
	Normal = 2,
	Low = 3
};

/** Existing timer/tick paths observed while the simulation scheduler runs in shadow mode. */
enum class ELegacySimulationProbe : uint8
{
	WorldStreaming = 0,
	DayNight,
	PlayerVitals,
	MobSpawner,
	MobUpdate,
	MobSunlight,
	Count
};

/** Stable deterministic ordering key for scheduled work. */
struct MINECRAFTDEWISH_API FSimulationScheduleKey
{
	FSimulationTick TriggerTick = 0;
	ESimulationPriority Priority = ESimulationPriority::Normal;
	uint64 StableOrder = 0;

	/** Returns true when A must execute before B. */
	static bool IsBefore(const FSimulationScheduleKey& A, const FSimulationScheduleKey& B)
	{
		if (A.TriggerTick != B.TriggerTick)
		{
			return A.TriggerTick < B.TriggerTick;
		}
		if (A.Priority != B.Priority)
		{
			return static_cast<uint8>(A.Priority) < static_cast<uint8>(B.Priority);
		}
		return A.StableOrder < B.StableOrder;
	}

	bool operator==(const FSimulationScheduleKey& Other) const = default;
};

/** Domain-defined identity used to coalesce duplicate scheduled work. */
struct MINECRAFTDEWISH_API FSimulationWorkKey
{
	uint64 PartitionId = 0;
	uint32 WorkType = 0;
	uint64 StableTargetId = 0;

	bool operator==(const FSimulationWorkKey& Other) const = default;
};

FORCEINLINE uint32 GetTypeHash(const FSimulationWorkKey& Key)
{
	return HashCombineFast(
		HashCombineFast(GetTypeHash(Key.PartitionId), GetTypeHash(Key.WorkType)),
		GetTypeHash(Key.StableTargetId));
}

/** Plain scheduled payload. It contains no UObject pointer or callback. */
struct MINECRAFTDEWISH_API FSimulationScheduledWork
{
	FSimulationScheduleKey Schedule;
	FSimulationWorkKey Work;
};

/**
 * Pure rollback policy for a migrated cadence path.
 *
 * Legacy execution is required whenever the scheduler is disabled, the path is not migrated,
 * or no live receiver is registered. This keeps a runtime CVar rollback safe.
 */
namespace SimulationCadencePolicy
{
	FORCEINLINE bool ShouldRunLegacy(
		const bool bShadowSchedulerEnabled,
		const bool bCadenceMigrated,
		const bool bHasReceiver)
	{
		return !bShadowSchedulerEnabled || !bCadenceMigrated || !bHasReceiver;
	}
}

/** Read-only scheduler and shadow-comparison counters. */
struct MINECRAFTDEWISH_API FSimulationTelemetrySnapshot
{
	FSimulationTick CurrentTick = 0;
	int32 PendingWork = 0;
	uint64 ExecutedWork = 0;
	uint64 CoalescedWork = 0;
	uint64 DeferredWork = 0;
	double DroppedTimeSeconds = 0.0;
	TStaticArray<uint64, static_cast<int32>(ELegacySimulationProbe::Count)> ExpectedExecutions{};
	TStaticArray<uint64, static_cast<int32>(ELegacySimulationProbe::Count)> ObservedExecutions{};
	TStaticArray<uint64, static_cast<int32>(ELegacySimulationProbe::Count)> DispatchedCadence{};
	TStaticArray<FSimulationTick, static_cast<int32>(ELegacySimulationProbe::Count)> MaximumObservedGapTicks{};
};
