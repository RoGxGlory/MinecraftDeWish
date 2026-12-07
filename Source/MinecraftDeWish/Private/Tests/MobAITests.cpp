#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/MobGoalScheduler.h"
#include "AI/MobMemoryBank.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMobGoalPriorityTest,
	"MinecraftDeWish.AI.Goal.HighestPriorityWins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMobGoalPriorityTest::RunTest(const FString& Parameters)
{
	FMobGoalScheduler Scheduler;
	Scheduler.Reset();

	TArray<FMobGoalCandidate> Candidates;
	Candidates.Add({EMobAIState::Idle, 0, true});
	Candidates.Add({EMobAIState::Wander, 10, true});
	Candidates.Add({EMobAIState::Chase, 50, true});
	Candidates.Add({EMobAIState::Attack, 80, true});

	TestEqual(TEXT("highest priority goal wins"),
		Scheduler.Evaluate(Candidates, 0.1f), EMobAIState::Attack);
	TestEqual(TEXT("one switch was recorded"), Scheduler.GetSwitchCount(), uint64(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMobGoalInterruptTest,
	"MinecraftDeWish.AI.Goal.InterruptRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMobGoalInterruptTest::RunTest(const FString& Parameters)
{
	TArray<FMobGoalCandidate> Candidates;
	Candidates.Add({EMobAIState::Idle, 0, true});
	Candidates.Add({EMobAIState::Chase, 50, true});
	Candidates.Add({EMobAIState::Flee, 90, true});

	FMobGoalScheduler Interruptible;
	Interruptible.Reset(EMobAIState::Chase);
	TestEqual(TEXT("higher-priority goal interrupts an interruptible goal"),
		Interruptible.Evaluate(Candidates, 0.1f), EMobAIState::Flee);

	FMobGoalScheduler Locked;
	Locked.Reset(EMobAIState::Chase);
	TArray<FMobGoalCandidate> LockedCandidates;
	LockedCandidates.Add({EMobAIState::Idle, 0, true});
	LockedCandidates.Add({EMobAIState::Chase, 50, false});
	LockedCandidates.Add({EMobAIState::Flee, 90, true});
	TestEqual(TEXT("a non-interruptible goal holds while it remains valid"),
		Locked.Evaluate(LockedCandidates, 0.1f), EMobAIState::Chase);

	LockedCandidates.RemoveAt(1);
	TestEqual(TEXT("a non-interruptible goal yields when its candidate disappears"),
		Locked.Evaluate(LockedCandidates, 0.1f), EMobAIState::Flee);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMobGoalTieTest,
	"MinecraftDeWish.AI.Goal.EqualPriorityKeepsCurrent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMobGoalTieTest::RunTest(const FString& Parameters)
{
	FMobGoalScheduler Scheduler;
	Scheduler.Reset(EMobAIState::Chase);

	TArray<FMobGoalCandidate> Candidates;
	Candidates.Add({EMobAIState::Chase, 50, true});
	Candidates.Add({EMobAIState::Attack, 50, true});
	TestEqual(TEXT("equal priority does not oscillate"),
		Scheduler.Evaluate(Candidates, 0.1f), EMobAIState::Chase);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMobMemoryExpiryTest,
	"MinecraftDeWish.AI.Memory.Expires",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMobMemoryExpiryTest::RunTest(const FString& Parameters)
{
	FMobMemoryBank Memory;
	Memory.SetLocation(EMobMemoryType::LastSeenLocation, FVector(10, 20, 30), 100.0, 5.0);

	FVector Location;
	TestTrue(TEXT("fresh location memory is readable"),
		Memory.GetLocation(EMobMemoryType::LastSeenLocation, 102.0, Location));
	TestTrue(TEXT("location value is preserved"), Location.Equals(FVector(10, 20, 30)));

	TestFalse(TEXT("expired location memory is not readable"),
		Memory.GetLocation(EMobMemoryType::LastSeenLocation, 106.0, Location));
	TestFalse(TEXT("expired memory is not considered present"),
		Memory.Has(EMobMemoryType::LastSeenLocation, 106.0));

	Memory.ClearExpired(106.0);
	TestEqual(TEXT("expired memory is removed"), Memory.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMobMemoryTargetTest,
	"MinecraftDeWish.AI.Memory.TargetActorAndLocation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMobMemoryTargetTest::RunTest(const FString& Parameters)
{
	AActor* Target = NewObject<AActor>(GetTransientPackage());
	TestNotNull(TEXT("target actor created"), Target);
	if (!Target)
	{
		return false;
	}

	FMobMemoryBank Memory;
	Memory.SetTarget(Target, FVector(1, 2, 3), 10.0, 4.0);

	TestTrue(TEXT("target actor is retained"),
		Memory.GetActor(EMobMemoryType::TargetActor, 12.0) == Target);
	FVector Location;
	TestTrue(TEXT("last seen location is retained"),
		Memory.GetLocation(EMobMemoryType::LastSeenLocation, 12.0, Location));

	TestNull(TEXT("target actor expires"),
		Memory.GetActor(EMobMemoryType::TargetActor, 15.0));
	TestFalse(TEXT("last seen location expires"),
		Memory.GetLocation(EMobMemoryType::LastSeenLocation, 15.0, Location));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
