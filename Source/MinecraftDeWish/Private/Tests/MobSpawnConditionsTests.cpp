#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MobSpawnerSystem.h"

/**
 * Verifies mob spawn-condition defaults and the graceful (no-world) behaviour of
 * the spawn-condition queries.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMobSpawnConditionsTest,
	"MinecraftDeWish.Mob.SpawnConditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMobSpawnConditionsTest::RunTest(const FString& Parameters)
{
	UMobSpawnerSystem* Spawner = NewObject<UMobSpawnerSystem>(GetTransientPackage());
	TestNotNull(TEXT("mob spawner created"), Spawner);
	if (!Spawner)
	{
		return false;
	}

	TestEqual(TEXT("default max mob cap is 20"), Spawner->MaxMobCap, 20);
	TestEqual(TEXT("default torch light radius is 5 blocks"), Spawner->TorchLightRadius, 5);
	TestEqual(TEXT("default min spawn distance is 24 blocks"), Spawner->MinSpawnDistance, 2400.0f);
	TestEqual(TEXT("default max spawn distance is 128 blocks"), Spawner->MaxSpawnDistance, 12800.0f);
	TestEqual(TEXT("default spawn interval is 2 seconds"), Spawner->SpawnInterval, 2.0f);
	TestTrue(TEXT("spawning enabled by default"), Spawner->bSpawningEnabled);
	TestTrue(TEXT("solo spawn distribution enabled by default"), Spawner->bSoloSpawnDistribution);

	// Without a world generator, spawn surfaces are invalid and no torch is found.
	TestFalse(TEXT("no valid spawn surface without world"), Spawner->IsValidSpawnSurface(0, 0, 0));
	TestFalse(TEXT("no nearby torch without world"), Spawner->HasNearbyTorch(0, 0, 0));
	// Light level defaults to full daylight when the world is unavailable.
	TestEqual(TEXT("light level defaults to 15 without world"), Spawner->CalculateLightLevel(FIntVector(0, 0, 0)), 15);

	// Mob cap boundary: a freshly created spawner tracks zero active mobs.
	TestEqual(TEXT("no active mobs initially"), Spawner->GetActiveMobCount(), 0);

	TestEqual(TEXT("one default spawn category is configured"), Spawner->CategorySettings.Num(), 1);
	if (Spawner->CategorySettings.Num() == 1)
	{
		const FMobSpawnCategorySettings& Monster = Spawner->CategorySettings[0];
		TestEqual(TEXT("default category is Monster"), Monster.Category, EMobSpawnCategory::Monster);
		TestEqual(TEXT("monster category cap is 20"), Monster.MaxMobs, 20);
		TestEqual(TEXT("local monster cap is 12"), Monster.LocalCap, 12);
		TestEqual(TEXT("spawn attempts per cycle is 6"), Monster.SpawnAttemptsPerCycle, 6);
		TestEqual(TEXT("group size minimum is 1"), Monster.GroupSizeMin, 1);
		TestEqual(TEXT("group size maximum is 1"), Monster.GroupSizeMax, 1);
		TestEqual(TEXT("default monster weight entries"), Monster.TypeWeights.Num(), 4);

		float TotalWeight = 0.0f;
		for (const FMobSpawnWeight& Weight : Monster.TypeWeights)
		{
			TotalWeight += Weight.Weight;
		}
		TestEqual(TEXT("default monster weights total 100"), TotalWeight, 100.0f, 0.001f);
	}

	// Floor classification keeps water, foliage, props, and bedrock out of natural spawns.
	TestTrue(TEXT("grass is a spawnable floor"),
		UMobSpawnerSystem::IsSpawnableFloorBlock(static_cast<uint8>(EBlockType::Grass)));
	TestTrue(TEXT("stone is a spawnable floor"),
		UMobSpawnerSystem::IsSpawnableFloorBlock(static_cast<uint8>(EBlockType::Stone)));
	TestFalse(TEXT("water is not a spawnable floor"),
		UMobSpawnerSystem::IsSpawnableFloorBlock(static_cast<uint8>(EBlockType::Water)));
	TestFalse(TEXT("leaves are not a spawnable floor"),
		UMobSpawnerSystem::IsSpawnableFloorBlock(static_cast<uint8>(EBlockType::Leaves)));
	TestFalse(TEXT("glass is not a spawnable floor"),
		UMobSpawnerSystem::IsSpawnableFloorBlock(static_cast<uint8>(EBlockType::Glass)));
	TestFalse(TEXT("bedrock is not a spawnable floor"),
		UMobSpawnerSystem::IsSpawnableFloorBlock(static_cast<uint8>(EBlockType::Bedrock)));
	TestFalse(TEXT("torches are not a spawnable floor"),
		UMobSpawnerSystem::IsSpawnableFloorBlock(static_cast<uint8>(EBlockType::Torch)));

	// Cap policy: global, category, and local caps all gate a new spawn.
	FMobSpawnCategorySettings CapSettings;
	CapSettings.MaxMobs = 20;
	CapSettings.LocalCap = 12;
	TestTrue(TEXT("under every cap allows a spawn"),
		MobSpawnLimits::CanSpawnAnother(10, 10, 10, 20, CapSettings));
	TestFalse(TEXT("global cap blocks a spawn"),
		MobSpawnLimits::CanSpawnAnother(20, 10, 10, 20, CapSettings));
	TestFalse(TEXT("category cap blocks a spawn"),
		MobSpawnLimits::CanSpawnAnother(10, 20, 10, 40, CapSettings));
	TestFalse(TEXT("local cap blocks a spawn"),
		MobSpawnLimits::CanSpawnAnother(10, 10, 12, 40, CapSettings));

	// Deterministic cycle RNG: same inputs reproduce the same sequence; tick changes it.
	FMobSpawnCycleRandom First;
	FMobSpawnCycleRandom Second;
	FMobSpawnCycleRandom OtherTick;
	First.Initialize(1337, 100, 7, 0);
	Second.Initialize(1337, 100, 7, 0);
	OtherTick.Initialize(1337, 101, 7, 0);
	TestEqual(TEXT("same seed produces the same first roll"),
		First.Stream.GetFraction(), Second.Stream.GetFraction(), 0.0f);
	TestTrue(TEXT("a different simulation tick changes the roll"),
		!FMath::IsNearlyEqual(First.Stream.GetFraction(), OtherTick.Stream.GetFraction(), 0.0001f));

	FMobSpawnCycleRandom Weighted;
	Weighted.Initialize(42, 1, 0, 0);
	TArray<FMobSpawnWeight> CreeperOnly;
	CreeperOnly.Add({EMobType::Creeper, 1.0f});
	TestEqual(TEXT("a single positive weight always selects that type"),
		Weighted.PickWeightedType(CreeperOnly), EMobType::Creeper);

	FMobSpawnCategorySettings GroupSettings;
	GroupSettings.GroupSizeMin = 2;
	GroupSettings.GroupSizeMax = 4;
	FMobSpawnCycleRandom GroupRandom;
	GroupRandom.Initialize(7, 7, 7, 0);
	for (int32 Index = 0; Index < 32; ++Index)
	{
		const int32 GroupSize = GroupRandom.PickGroupSize(GroupSettings);
		TestTrue(TEXT("group size stays within configured bounds"),
			GroupSize >= 2 && GroupSize <= 4);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS