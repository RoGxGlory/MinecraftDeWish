#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DayNightCycleSystem.h"

/**
 * New worlds must begin in daylight. The old 0.05 default mapped to 07:12, which is before
 * sunrise at the Celestial Vault's configured location and date, so the sky opened at night
 * even though IsDay() reported day.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayNightStartsInDaylightTest,
	"MinecraftDeWish.DayNight.StartsInDaylight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayNightStartsInDaylightTest::RunTest(const FString& Parameters)
{
	UDayNightCycleSystem* Cycle = NewObject<UDayNightCycleSystem>(GetTransientPackage());
	TestNotNull(TEXT("day/night system created"), Cycle);
	if (!Cycle)
	{
		return false;
	}

	TestEqual(TEXT("default initial time is noon"), Cycle->InitialTimeOfDay, 0.25f);
	TestTrue(TEXT("a fresh clock starts in daylight"), Cycle->IsDay());
	TestEqual(TEXT("a fresh clock reads Day 1, 12:00"), Cycle->GetTimeString(),
		FString(TEXT("Day 1, 12:00")));

	// 0.0 = 06:00 and 0.5 = 18:00; a save or a debug warp must still be able to reach night.
	Cycle->SetTimeOfDay(0.75f);
	TestTrue(TEXT("midnight is still night"), Cycle->IsNight());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
