#pragma once

#include "CoreMinimal.h"
#include "MobTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "EntityRecordSubsystem.generated.h"

class AMobCharacter;
class AWorldGenerator;
class UMobSpawnerSystem;

/** Stable plain-data representation of one mob while it has no active Actor. */
struct MINECRAFTDEWISH_API FEntityRecord
{
	uint64 EntityId = 0;
	EMobType MobType = EMobType::RockElemental;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.0f;
	float Health = 20.0f;
	bool bAlive = true;
	bool bPersistent = true;

	bool operator==(const FEntityRecord& Other) const = default;
};

/**
 * Owns stable mob records and activation.
 *
 * Active actors are the simulation representation. Every mob also has a record; when the actor
 * leaves an EntityTicking chunk it is captured into that record and destroyed, then restored when
 * its chunk becomes simulated again. This is the Minecraft persistent-entity-section pattern
 * expressed as a World subsystem.
 */
UCLASS()
class MINECRAFTDEWISH_API UEntityRecordSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Register an actor that came from the spawner or was placed manually. */
	FEntityRecord RegisterActor(AMobCharacter* Mob);

	/** Register an actor whose stable id was assigned before FinishSpawning. */
	void RegisterActiveActor(AMobCharacter* Mob);

	/** Remove the active mapping but keep the persistent record. */
	void UnregisterActiveActor(AMobCharacter* Mob);

	/** Remove the record permanently (death, explicit cleanup). */
	void RemoveRecord(uint64 EntityId);

	/** Capture position, type, and health from an active actor. */
	void UpdateRecordFromActor(AMobCharacter* Mob);

	/** Capture the actor into its record and destroy the Actor. */
	void DeactivateActor(AMobCharacter* Mob);

	/** Spawn the Actor for a record when its chunk is entity-ticking. */
	AMobCharacter* ActivateRecord(const FEntityRecord& Record, AWorldGenerator* WorldGenerator);

	/** Run one activation/deactivation pass. */
	void UpdateActivation(AWorldGenerator* WorldGenerator);

	/** Save all records after refreshing active actors. Returns false on I/O failure. */
	bool SaveRecords(const AWorldGenerator* WorldGenerator);

	/** Load records for a world. Returns false when no save exists or the file is invalid. */
	bool LoadRecords(const AWorldGenerator* WorldGenerator);

	void ClearAll();

	UFUNCTION(BlueprintPure, Category = "Entity|Records")
	int32 GetRecordCount() const { return Records.Num(); }

	UFUNCTION(BlueprintPure, Category = "Entity|Records")
	int32 GetActiveActorCount() const;

	bool GetRecord(uint64 EntityId, FEntityRecord& OutRecord) const;
	const TMap<uint64, FEntityRecord>& GetRecords() const { return Records; }

	/** Next stable id, persisted with the record file. */
	uint64 GetNextEntityId() const { return NextEntityId; }

private:
	void StartActivationTimer();
	void StopActivationTimer();
	void OnActivationTimer();
	AMobCharacter* FindMobForRecord(uint64 EntityId) const;
	FString GetRecordsFilePath(const AWorldGenerator* WorldGenerator) const;
	void RefreshAllActiveRecords();

	TMap<uint64, FEntityRecord> Records;
	TMap<uint64, TWeakObjectPtr<AMobCharacter>> ActiveActors;
	uint64 NextEntityId = 1;
	FTimerHandle ActivationTimerHandle;
};
