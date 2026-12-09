#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MobCharacter.h"
#include "World/EntityRecordSubsystem.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "WorldGenerator.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FEntityRecordIdentityTest,
	"MinecraftDeWish.Entities.RecordIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FEntityRecordIdentityTest::RunTest(const FString& Parameters)
{
	UEntityRecordSubsystem* Records = NewObject<UEntityRecordSubsystem>(GetTransientPackage());
	AMobCharacter* Mob = NewObject<AMobCharacter>(GetTransientPackage());
	TestNotNull(TEXT("record subsystem created"), Records);
	TestNotNull(TEXT("mob created"), Mob);
	if (!Records || !Mob)
	{
		return false;
	}

	Mob->MobType = EMobType::RockElemental;
	Mob->CurrentHealth = 17.0f;
	const FEntityRecord First = Records->RegisterActor(Mob);
	TestEqual(TEXT("first record gets id 1"), First.EntityId, uint64(1));
	TestEqual(TEXT("actor receives the same id"), Mob->EntityId, uint64(1));
	TestTrue(TEXT("actor is marked as assigned"), Mob->bEntityIdAssigned);
	TestEqual(TEXT("one record exists"), Records->GetRecordCount(), 1);
	TestEqual(TEXT("one active actor exists"), Records->GetActiveActorCount(), 1);

	Mob->MobType = EMobType::WeepingAngel;
	Mob->CurrentHealth = 7.0f;
	Records->UpdateRecordFromActor(Mob);

	FEntityRecord Stored;
	TestTrue(TEXT("record can be read"), Records->GetRecord(First.EntityId, Stored));
	TestEqual(TEXT("record type follows the actor"), Stored.MobType, EMobType::WeepingAngel);
	TestEqual(TEXT("record health follows the actor"), Stored.Health, 7.0f, 0.001f);

	Records->RemoveRecord(First.EntityId);
	TestEqual(TEXT("removing a record clears it"), Records->GetRecordCount(), 0);
	TestEqual(TEXT("removing a record clears the active mapping"), Records->GetActiveActorCount(), 0);

	AMobCharacter* Second = NewObject<AMobCharacter>(GetTransientPackage());
	TestNotNull(TEXT("second mob created"), Second);
	if (Second)
	{
		Second->EntityId = 42;
		Second->bEntityIdAssigned = true;
		Records->RegisterActiveActor(Second);
		TestTrue(TEXT("pre-assigned id is preserved"), Records->GetRecord(42, Stored));
		TestEqual(TEXT("pre-assigned id is the stored key"), Stored.EntityId, uint64(42));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FEntityRecordPersistenceTest,
	"MinecraftDeWish.Entities.RecordPersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FEntityRecordPersistenceTest::RunTest(const FString& Parameters)
{
	AWorldGenerator* World = NewObject<AWorldGenerator>(GetTransientPackage());
	UEntityRecordSubsystem* Records = NewObject<UEntityRecordSubsystem>(GetTransientPackage());
	AMobCharacter* Mob = NewObject<AMobCharacter>(GetTransientPackage());
	TestNotNull(TEXT("test world generator created"), World);
	TestNotNull(TEXT("record subsystem created"), Records);
	TestNotNull(TEXT("mob created"), Mob);
	if (!World || !Records || !Mob)
	{
		return false;
	}

	constexpr int32 TestSeed = 987654;
	World->WorldSeed = TestSeed;
	Mob->MobType = EMobType::Spider;
	Mob->CurrentHealth = 11.0f;
	const FEntityRecord Saved = Records->RegisterActor(Mob);

	TestTrue(TEXT("records save to disk"), Records->SaveRecords(World));
	Records->ClearAll();
	TestTrue(TEXT("records load from disk"), Records->LoadRecords(World));

	FEntityRecord Loaded;
	TestTrue(TEXT("saved record is restored"), Records->GetRecord(Saved.EntityId, Loaded));
	TestEqual(TEXT("restored type"), Loaded.MobType, EMobType::Spider);
	TestEqual(TEXT("restored health"), Loaded.Health, 11.0f, 0.001f);
	TestTrue(TEXT("next id advances past the restored record"),
		Records->GetNextEntityId() > Saved.EntityId);

	const FString Directory = FPaths::Combine(
		FPaths::ProjectSavedDir(),
		TEXT("SaveGames"),
		FString::Printf(TEXT("World_%d"), TestSeed));
	IFileManager::Get().DeleteDirectory(*Directory, false, true);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
