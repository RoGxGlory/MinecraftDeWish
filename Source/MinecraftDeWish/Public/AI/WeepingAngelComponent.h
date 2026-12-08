#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeepingAngelComponent.generated.h"

class AMobCharacter;
class AWorldGenerator;
class UDayNightCycleSystem;
class UStaticMesh;
class UStaticMeshComponent;

/** High-level Angel behavior. The component owns movement, observation, breach, and contact. */
UENUM(BlueprintType)
enum class EAngelState : uint8
{
	Dormant     = 0 UMETA(DisplayName = "Dormant"),
	Statue      = 1 UMETA(DisplayName = "Statue"),
	Stalk       = 2 UMETA(DisplayName = "Stalk"),
	Investigate = 3 UMETA(DisplayName = "Investigate"),
	Search      = 4 UMETA(DisplayName = "Search"),
	Breach      = 5 UMETA(DisplayName = "Breach"),
	Attack      = 6 UMETA(DisplayName = "Attack")
};

/**
 * Weeping Angel rules component.
 *
 * Attach to a BP_WeepingAngel child of AMobCharacter. The component finds a UStaticMeshComponent
 * for pose swapping, observes the player, enforces the light/observation gate, kills on contact,
 * breaches adjacent blocks on a flat timer, and hears WorldGenerator noise events.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MINECRAFTDEWISH_API UWeepingAngelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeepingAngelComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintPure, Category = "Angel")
	EAngelState GetAngelState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Angel")
	bool IsObserved() const;

	UFUNCTION(BlueprintPure, Category = "Angel")
	float GetObservationSeconds() const { return ObservationSeconds; }

	/** Future camera/NPC observers feed their gaze here. */
	UFUNCTION(BlueprintCallable, Category = "Angel")
	void SetExternallyObserved(bool bObserved);

	/** Explicit noise hook for scripted events; WorldGenerator noises are bound automatically. */
	UFUNCTION(BlueprintCallable, Category = "Angel")
	void NotifyNoise(const FVector& Origin, float Loudness);

	// ==================== TUNING ====================

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Observation", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float ObservationLatchTime = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Observation", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float PlayerFOVHalfAngle = 55.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Observation", meta = (ClampMin = "1.0", ClampMax = "100.0"))
	float PlayerObserveRangeBlocks = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Movement", meta = (ClampMin = "1.0", ClampMax = "300.0"))
	float ActivationRadiusBlocks = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Movement", meta = (ClampMin = "10.0", ClampMax = "3000.0"))
	float AngelSpeed = 650.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Movement", meta = (ClampMin = "0.1", ClampMax = "10.0"))
	float AttackRangeBlocks = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Breach", meta = (ClampMin = "0.25", ClampMax = "30.0"))
	float BlockBreakInterval = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Noise", meta = (ClampMin = "3.0", ClampMax = "30.0"))
	float InvestigateLinger = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Light", meta = (ClampMin = "0", ClampMax = "15"))
	int32 AngelLightThreshold = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Noise", meta = (ClampMin = "0", ClampMax = "12"))
	int32 HearingWallPenalty = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Light", meta = (ClampMin = "1", ClampMax = "12"))
	int32 TorchLightRadius = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Angel|Debug")
	bool bLogStateChanges = false;

	// ==================== POSES ====================

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Angel|Poses")
	TArray<TSoftObjectPtr<UStaticMesh>> IdlePoses;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Angel|Poses")
	TArray<TSoftObjectPtr<UStaticMesh>> StalkPoses;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Angel|Poses")
	TArray<TSoftObjectPtr<UStaticMesh>> AttackPoses;

private:
	void EnsureWorldReferences();
	void UpdateObservation(float DeltaTime);
	void UpdateState(float DeltaTime);
	void SetState(EAngelState NewState);
	void ApplyPose();
	void StopAngel();
	void MoveToward(const FVector& Target, float DeltaTime);
	bool HasLineOfSightTo(const FVector& Target) const;
	bool IsInDarkness() const;
	bool TryBreach(float DeltaTime);
	int32 CountSolidBlocksBetween(const FVector& From, const FVector& To) const;
	APawn* GetPlayerPawn() const;
	void KillPlayer(APawn* Player);
	void SetPoseFrom(const TArray<TSoftObjectPtr<UStaticMesh>>& Poses);

	UFUNCTION()
	void OnWorldNoise(FVector Location, float Loudness);

	UPROPERTY()
	TWeakObjectPtr<AMobCharacter> OwnerMob;

	TWeakObjectPtr<AWorldGenerator> WorldGenerator;
	TWeakObjectPtr<UDayNightCycleSystem> DayNight;
	TWeakObjectPtr<UStaticMeshComponent> PoseMesh;

	EAngelState State = EAngelState::Dormant;
	FVector InvestigationLocation = FVector::ZeroVector;
	float ObservationSeconds = 0.0f;
	float BreachTimer = 0.0f;
	float SearchTimer = 0.0f;
	float CachedBlockScale = 100.0f;
	bool bActivated = false;
	bool bObservationLatched = false;
	bool bExternalObserved = false;
	bool bHasInvestigation = false;
	bool bNoiseBound = false;
	bool bDark = false;
};
