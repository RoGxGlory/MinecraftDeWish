#include "Simulation/DeterministicScheduler.h"

bool FDeterministicSimulationScheduler::Schedule(
	const FSimulationTick TriggerTick,
	const ESimulationPriority Priority,
	const FSimulationWorkKey& Work)
{
	FPartitionQueue& Partition = Partitions.FindOrAdd(Work.PartitionId);
	if (Partition.PendingKeys.Contains(Work))
	{
		++CoalescedCount;
		return false;
	}

	const bool bHadHead = !Partition.Heap.IsEmpty();
	const FSimulationScheduleKey PreviousHead = bHadHead ? Partition.Heap[0].Schedule : FSimulationScheduleKey();

	FSimulationScheduledWork Entry;
	Entry.Schedule.TriggerTick = TriggerTick;
	Entry.Schedule.Priority = Priority;
	Entry.Schedule.StableOrder = NextStableOrder++;
	Entry.Work = Work;
	Partition.Heap.HeapPush(Entry, FWorkHeapPredicate());
	Partition.PendingKeys.Add(Work);
	++PendingCount;

	if (!bHadHead || !(Partition.Heap[0].Schedule == PreviousHead))
	{
		PublishPartitionHead(Work.PartitionId, Partition);
	}
	return true;
}

int32 FDeterministicSimulationScheduler::DrainDue(
	const FSimulationTick CurrentTick,
	const int32 Budget,
	TFunctionRef<bool(uint64 PartitionId)> IsPartitionActive,
	TArray<FSimulationScheduledWork>& OutWork)
{
	if (Budget <= 0 || PartitionHeadHeap.IsEmpty())
	{
		return 0;
	}

	// Superseded heads are consumed lazily; rebuild before they can accumulate without bound.
	if (StaleHeadCount > FMath::Max(32, Partitions.Num()))
	{
		RebuildPartitionHeadHeap();
	}

	TArray<FPartitionHead, TInlineAllocator<16>> InactiveHeads;
	const int32 InitialOutputCount = OutWork.Num();

	while (OutWork.Num() - InitialOutputCount < Budget && !PartitionHeadHeap.IsEmpty())
	{
		FPartitionHead Head;
		PartitionHeadHeap.HeapPop(Head, FHeadHeapPredicate(), EAllowShrinking::No);

		FPartitionQueue* Partition = Partitions.Find(Head.PartitionId);
		if (!Partition || !IsCurrentHead(Head, *Partition))
		{
			++StaleHeadCount;
			continue;
		}
		if (Head.Schedule.TriggerTick > CurrentTick)
		{
			PartitionHeadHeap.HeapPush(Head, FHeadHeapPredicate());
			break;
		}
		if (!IsPartitionActive(Head.PartitionId))
		{
			InactiveHeads.Add(Head);
			continue;
		}

		FSimulationScheduledWork Entry;
		Partition->Heap.HeapPop(Entry, FWorkHeapPredicate(), EAllowShrinking::No);
		Partition->PendingKeys.Remove(Entry.Work);
		--PendingCount;
		OutWork.Add(Entry);
		PublishPartitionHead(Head.PartitionId, *Partition);
	}

	for (const FPartitionHead& Head : InactiveHeads)
	{
		PartitionHeadHeap.HeapPush(Head, FHeadHeapPredicate());
	}

	const int32 DrainedCount = OutWork.Num() - InitialOutputCount;
	if (DrainedCount == Budget)
	{
		DeferredCount += CountDueActiveWork(CurrentTick, IsPartitionActive);
	}
	return DrainedCount;
}

void FDeterministicSimulationScheduler::Reset()
{
	Partitions.Reset();
	PartitionHeadHeap.Reset();
	StaleHeadCount = 0;
	NextStableOrder = 0;
	PendingCount = 0;
	CoalescedCount = 0;
	DeferredCount = 0;
}

void FDeterministicSimulationScheduler::PublishPartitionHead(uint64 PartitionId, FPartitionQueue& Partition)
{
	++Partition.HeadGeneration;
	if (Partition.Heap.IsEmpty())
	{
		return;
	}

	FPartitionHead Head;
	Head.PartitionId = PartitionId;
	Head.Schedule = Partition.Heap[0].Schedule;
	Head.Generation = Partition.HeadGeneration;
	PartitionHeadHeap.HeapPush(Head, FHeadHeapPredicate());
}

bool FDeterministicSimulationScheduler::IsCurrentHead(
	const FPartitionHead& Candidate,
	const FPartitionQueue& Partition) const
{
	return !Partition.Heap.IsEmpty()
		&& Candidate.Generation == Partition.HeadGeneration
		&& Candidate.Schedule == Partition.Heap[0].Schedule;
}

void FDeterministicSimulationScheduler::RebuildPartitionHeadHeap()
{
	PartitionHeadHeap.Reset();
	StaleHeadCount = 0;
	for (TPair<uint64, FPartitionQueue>& Pair : Partitions)
	{
		PublishPartitionHead(Pair.Key, Pair.Value);
	}
}

int32 FDeterministicSimulationScheduler::CountDueActiveWork(
	const FSimulationTick CurrentTick,
	TFunctionRef<bool(uint64)> IsPartitionActive) const
{
	int32 Count = 0;
	for (const TPair<uint64, FPartitionQueue>& Pair : Partitions)
	{
		if (!IsPartitionActive(Pair.Key))
		{
			continue;
		}
		for (const FSimulationScheduledWork& Entry : Pair.Value.Heap)
		{
			Count += Entry.Schedule.TriggerTick <= CurrentTick ? 1 : 0;
		}
	}
	return Count;
}
