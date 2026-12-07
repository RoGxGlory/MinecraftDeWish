#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Simulation/DeterministicScheduler.h"
#include "Simulation/FixedStepClock.h"
#include "Simulation/SimulationTypes.h"

namespace SimulationFoundationTests
{
	FSimulationWorkKey MakeWork(const uint64 Partition, const uint32 Type, const uint64 Target)
	{
		FSimulationWorkKey Work;
		Work.PartitionId = Partition;
		Work.WorkType = Type;
		Work.StableTargetId = Target;
		return Work;
	}

	int32 AdvanceSequence(FFixedStepClock& Clock, const double DeltaSeconds, const int32 FrameCount)
	{
		int32 Steps = 0;
		for (int32 Frame = 0; Frame < FrameCount; ++Frame)
		{
			Steps += Clock.Advance(DeltaSeconds).StepsToRun;
		}
		return Steps;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFixedStepFrameRateIndependenceTest,
	"MinecraftDeWish.Simulation.Clock.FrameRateIndependent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFixedStepFrameRateIndependenceTest::RunTest(const FString& Parameters)
{
	FFixedStepClock FastFrames;
	FFixedStepClock SlowFrames;
	TestEqual(TEXT("100 x 10 ms frames produce 20 fixed steps"),
		SimulationFoundationTests::AdvanceSequence(FastFrames, 0.01, 100), 20);
	TestEqual(TEXT("20 x 50 ms frames produce the same 20 fixed steps"),
		SimulationFoundationTests::AdvanceSequence(SlowFrames, 0.05, 20), 20);
	TestTrue(TEXT("both sequences retain equivalent remainders"),
		FMath::IsNearlyEqual(FastFrames.GetAccumulatedSeconds(), SlowFrames.GetAccumulatedSeconds(), 1.0e-9));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFixedStepCatchUpBoundTest,
	"MinecraftDeWish.Simulation.Clock.CatchUpIsBounded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFixedStepCatchUpBoundTest::RunTest(const FString& Parameters)
{
	FFixedStepClockConfig Config;
	Config.FixedStepSeconds = 0.05;
	Config.MaxStepsPerFrame = 4;
	Config.MaxAccumulatedSeconds = 0.25;
	FFixedStepClock Clock(Config);

	const FFixedStepAdvanceResult Result = Clock.Advance(1.0);
	TestEqual(TEXT("one frame never runs more than the catch-up budget"), Result.StepsToRun, 4);
	TestTrue(TEXT("excess wall time is reported"), FMath::IsNearlyEqual(Result.DroppedSeconds, 0.75, 1.0e-9));
	TestTrue(TEXT("bounded backlog remains for later frames"), FMath::IsNearlyEqual(Result.RemainingSeconds, 0.05, 1.0e-9));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSimulationSchedulerOrderingTest,
	"MinecraftDeWish.Simulation.Scheduler.OrdersDeterministically",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimulationSchedulerOrderingTest::RunTest(const FString& Parameters)
{
	FDeterministicSimulationScheduler Scheduler;
	Scheduler.Schedule(5, ESimulationPriority::Normal, SimulationFoundationTests::MakeWork(20, 1, 1));
	Scheduler.Schedule(4, ESimulationPriority::Low, SimulationFoundationTests::MakeWork(10, 1, 2));
	Scheduler.Schedule(5, ESimulationPriority::High, SimulationFoundationTests::MakeWork(30, 1, 3));
	Scheduler.Schedule(5, ESimulationPriority::High, SimulationFoundationTests::MakeWork(40, 1, 4));

	TArray<FSimulationScheduledWork> Due;
	Scheduler.DrainDue(5, 8, [](uint64) { return true; }, Due);
	TestEqual(TEXT("all due work drained"), Due.Num(), 4);
	if (Due.Num() == 4)
	{
		TestEqual(TEXT("earlier trigger tick first"), Due[0].Work.StableTargetId, uint64(2));
		TestEqual(TEXT("higher priority first at equal trigger"), Due[1].Work.StableTargetId, uint64(3));
		TestEqual(TEXT("stable insertion order breaks equal priority ties"), Due[2].Work.StableTargetId, uint64(4));
		TestEqual(TEXT("normal priority follows high priority"), Due[3].Work.StableTargetId, uint64(1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSimulationSchedulerCoalescingTest,
	"MinecraftDeWish.Simulation.Scheduler.CoalescesDuplicates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimulationSchedulerCoalescingTest::RunTest(const FString& Parameters)
{
	FDeterministicSimulationScheduler Scheduler;
	const FSimulationWorkKey Work = SimulationFoundationTests::MakeWork(1, 7, 99);
	TestTrue(TEXT("first work schedules"), Scheduler.Schedule(10, ESimulationPriority::Normal, Work));
	TestFalse(TEXT("same work key is coalesced"), Scheduler.Schedule(2, ESimulationPriority::Immediate, Work));
	TestEqual(TEXT("only one item remains"), Scheduler.Num(), 1);
	TestEqual(TEXT("coalescence is counted"), Scheduler.GetCoalescedCount(), uint64(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSimulationSchedulerBudgetTest,
	"MinecraftDeWish.Simulation.Scheduler.DefersWithoutReordering",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimulationSchedulerBudgetTest::RunTest(const FString& Parameters)
{
	FDeterministicSimulationScheduler Scheduler;
	for (uint64 Target = 1; Target <= 3; ++Target)
	{
		Scheduler.Schedule(1, ESimulationPriority::Normal, SimulationFoundationTests::MakeWork(Target, 1, Target));
	}

	TArray<FSimulationScheduledWork> FirstDrain;
	Scheduler.DrainDue(1, 2, [](uint64) { return true; }, FirstDrain);
	TestEqual(TEXT("first drain respects budget"), FirstDrain.Num(), 2);
	TestEqual(TEXT("one item remains pending"), Scheduler.Num(), 1);
	TestEqual(TEXT("remaining due work is counted as deferred"), Scheduler.GetDeferredCount(), uint64(1));

	TArray<FSimulationScheduledWork> SecondDrain;
	Scheduler.DrainDue(1, 2, [](uint64) { return true; }, SecondDrain);
	TestEqual(TEXT("second drain receives the remainder"), SecondDrain.Num(), 1);
	if (FirstDrain.Num() == 2 && SecondDrain.Num() == 1)
	{
		TestEqual(TEXT("stable order survived deferral"), FirstDrain[0].Work.StableTargetId, uint64(1));
		TestEqual(TEXT("stable order survived deferral"), FirstDrain[1].Work.StableTargetId, uint64(2));
		TestEqual(TEXT("stable order survived deferral"), SecondDrain[0].Work.StableTargetId, uint64(3));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSimulationCadenceRollbackPolicyTest,
	"MinecraftDeWish.Simulation.Cadence.RollbackPolicy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimulationCadenceRollbackPolicyTest::RunTest(const FString& Parameters)
{
	using SimulationCadencePolicy::ShouldRunLegacy;
	TestFalse(TEXT("scheduler runs only when enabled, migrated, and a receiver exists"),
		ShouldRunLegacy(true, true, true));
	TestTrue(TEXT("disabled scheduler restores legacy execution"),
		ShouldRunLegacy(false, true, true));
	TestTrue(TEXT("unmigrated path keeps legacy execution"),
		ShouldRunLegacy(true, false, true));
	TestTrue(TEXT("missing receiver restores legacy execution"),
		ShouldRunLegacy(true, true, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSimulationSchedulerInactivePartitionTest,
	"MinecraftDeWish.Simulation.Scheduler.PreservesInactivePartitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimulationSchedulerInactivePartitionTest::RunTest(const FString& Parameters)
{
	FDeterministicSimulationScheduler Scheduler;
	Scheduler.Schedule(1, ESimulationPriority::High, SimulationFoundationTests::MakeWork(10, 1, 10));
	Scheduler.Schedule(1, ESimulationPriority::Normal, SimulationFoundationTests::MakeWork(20, 1, 20));

	TArray<FSimulationScheduledWork> ActiveOnly;
	Scheduler.DrainDue(1, 4, [](const uint64 Partition) { return Partition == 20; }, ActiveOnly);
	TestEqual(TEXT("active partition is not blocked by earlier inactive work"), ActiveOnly.Num(), 1);
	TestEqual(TEXT("inactive partition remains queued"), Scheduler.Num(), 1);

	TArray<FSimulationScheduledWork> Reactivated;
	Scheduler.DrainDue(1, 4, [](uint64) { return true; }, Reactivated);
	TestEqual(TEXT("reactivated partition drains its retained work"), Reactivated.Num(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
