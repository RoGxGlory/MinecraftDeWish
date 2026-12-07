#pragma once

#include "CoreMinimal.h"
#include "Simulation/SimulationTypes.h"
#include "Templates/Function.h"

/**
 * Deterministic partitioned scheduled-work queue inspired by Minecraft LevelTicks.
 *
 * Work is coalesced by FSimulationWorkKey. Due partition heads are globally ordered without
 * iterating TMap authority order. Inactive partitions retain their work and cannot block active
 * partitions with later keys.
 */
class MINECRAFTDEWISH_API FDeterministicSimulationScheduler
{
public:
	/** Schedule work. Returns false when the same work key is already pending. */
	bool Schedule(FSimulationTick TriggerTick, ESimulationPriority Priority, const FSimulationWorkKey& Work);

	/**
	 * Drain at most Budget active items due at CurrentTick.
	 *
	 * IsPartitionActive must be a pure query. Drained entries are returned in deterministic order.
	 */
	int32 DrainDue(
		FSimulationTick CurrentTick,
		int32 Budget,
		TFunctionRef<bool(uint64 PartitionId)> IsPartitionActive,
		TArray<FSimulationScheduledWork>& OutWork);

	/** Remove all work and reset stable insertion order. */
	void Reset();

	/** Total pending work across every partition. */
	int32 Num() const { return PendingCount; }

	/** Number of duplicate schedule attempts rejected since Reset. */
	uint64 GetCoalescedCount() const { return CoalescedCount; }

	/** Number of due active entries left pending because the drain budget was exhausted. */
	uint64 GetDeferredCount() const { return DeferredCount; }

private:
	struct FPartitionQueue
	{
		TArray<FSimulationScheduledWork> Heap;
		TSet<FSimulationWorkKey> PendingKeys;
		uint64 HeadGeneration = 0;
	};

	struct FPartitionHead
	{
		uint64 PartitionId = 0;
		FSimulationScheduleKey Schedule;
		uint64 Generation = 0;
	};

	struct FWorkHeapPredicate
	{
		bool operator()(const FSimulationScheduledWork& A, const FSimulationScheduledWork& B) const
		{
			return FSimulationScheduleKey::IsBefore(A.Schedule, B.Schedule);
		}
	};

	struct FHeadHeapPredicate
	{
		bool operator()(const FPartitionHead& A, const FPartitionHead& B) const
		{
			if (A.Schedule == B.Schedule)
			{
				return A.PartitionId < B.PartitionId;
			}
			return FSimulationScheduleKey::IsBefore(A.Schedule, B.Schedule);
		}
	};

	void PublishPartitionHead(uint64 PartitionId, FPartitionQueue& Partition);
	bool IsCurrentHead(const FPartitionHead& Candidate, const FPartitionQueue& Partition) const;
	void RebuildPartitionHeadHeap();
	int32 CountDueActiveWork(FSimulationTick CurrentTick, TFunctionRef<bool(uint64)> IsPartitionActive) const;

	TMap<uint64, FPartitionQueue> Partitions;
	TArray<FPartitionHead> PartitionHeadHeap;
	int32 StaleHeadCount = 0;
	uint64 NextStableOrder = 0;
	int32 PendingCount = 0;
	uint64 CoalescedCount = 0;
	uint64 DeferredCount = 0;
};
