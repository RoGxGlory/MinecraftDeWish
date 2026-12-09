#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MobCharacter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMobSoftDespawnRulesTest,
	"MinecraftDeWish.Mobs.SoftDespawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMobSoftDespawnRulesTest::RunTest(const FString& Parameters)
{
	constexpr float DespawnDistance = 3200.0f;
	constexpr float DespawnTime = 30.0f;

	TestFalse(TEXT("a nearby mob never soft-despawns"),
		AMobCharacter::ShouldSoftDespawn(false, 999.0f, 1000.0f, DespawnDistance, DespawnTime, 1));
	TestFalse(TEXT("a far mob needs the full idle time"),
		AMobCharacter::ShouldSoftDespawn(false, 29.0f, 4000.0f, DespawnDistance, DespawnTime, 1));
	TestTrue(TEXT("a far, idle natural mob despawns"),
		AMobCharacter::ShouldSoftDespawn(false, 31.0f, 4000.0f, DespawnDistance, DespawnTime, 1));
	TestFalse(TEXT("a persistent mob never soft-despawns"),
		AMobCharacter::ShouldSoftDespawn(true, 999.0f, 4000.0f, DespawnDistance, DespawnTime, 1));

	// Deterministic per-entity jitter: entity 6 waits 36 s, entity 0 waits 30 s.
	TestFalse(TEXT("entity jitter delays despawn before its deadline"),
		AMobCharacter::ShouldSoftDespawn(false, 35.0f, 4000.0f, DespawnDistance, DespawnTime, 6));
	TestTrue(TEXT("entity jitter allows despawn at its deadline"),
		AMobCharacter::ShouldSoftDespawn(false, 36.0f, 4000.0f, DespawnDistance, DespawnTime, 6));

	// Exactly at the radius is still protected (Minecraft uses > noDespawnDistance).
	TestFalse(TEXT("the soft-despawn radius is exclusive"),
		AMobCharacter::ShouldSoftDespawn(false, 60.0f, DespawnDistance, DespawnDistance, DespawnTime, 0));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
