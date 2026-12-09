#pragma once

#include "CoreMinimal.h"
#include "MobCharacter.h"
#include "EyeElementalCharacter.generated.h"

class AEyeElementalBeam;
class UNiagaraComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

/** Attack phases of the Eye Elemental laser. */
UENUM(BlueprintType)
enum class EEyeElementalAttackState : uint8
{
	Idle      = 0 UMETA(DisplayName = "Idle"),
	Charging  = 1 UMETA(DisplayName = "Charging"),
	Firing    = 2 UMETA(DisplayName = "Firing"),
	Recovery  = 3 UMETA(DisplayName = "Recovery")
};

/**
 * Per-stone orbit parameters. Each of the eight stone clusters gets its own speed,
 * height, bob and tilt so the shell moves asynchronously instead of rotating as one block.
 */
USTRUCT(BlueprintType)
struct MINECRAFTDEWISH_API FEyeStoneOrbitSettings
{
	GENERATED_BODY()

	/** Orbit speed around the eye, in degrees per second (negative = opposite direction). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit")
	float YawSpeedDegrees = 12.0f;

	/** Vertical offset from the eye center, in cm. Spreads the stones into altitude bands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit")
	float HeightOffset = 0.0f;

	/** Vertical bob amplitude, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit")
	float BobAmplitude = 5.0f;

	/** Vertical bob frequency, in Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit")
	float BobFrequency = 0.45f;

	/** Phase offset for bob and tilt, in radians. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit")
	float PhaseOffset = 0.0f;

	/** Tilt wobble amplitude around the eye, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit")
	float TiltAmplitudeDegrees = 4.0f;

	/** Tilt wobble frequency, in Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Orbit")
	float TiltFrequency = 0.3f;
};

/**
 * AEyeElementalCharacter
 *
 * Static-mesh replacement for the Skeleton. A floating eyeball surrounded by eight
 * independently orbiting stone clusters. It hovers above the ground, keeps its distance
 * from the player, and after a visible charge-up fires a large magenta laser beam that
 * damages in ticks while the player stays in the beam.
 *
 * The inherited skeletal mesh is hidden; all visuals are static mesh components.
 */
UCLASS(BlueprintType, Blueprintable)
class MINECRAFTDEWISH_API AEyeElementalCharacter : public AMobCharacter
{
	GENERATED_BODY()

public:
	AEyeElementalCharacter();

	virtual void InitializeMob(EMobType InType, AWorldGenerator* InWorldGen) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Orbit rotation for one stone at a given time. Pure so tests can validate the motion. */
	static FRotator ComputeStoneOrbitRotation(float TimeSeconds, const FEyeStoneOrbitSettings& Settings);

	/** Vertical bob offset for one stone at a given time, in cm. */
	static float ComputeStoneBobOffset(float TimeSeconds, const FEyeStoneOrbitSettings& Settings);

	UFUNCTION(BlueprintPure, Category = "Mob|Visual")
	UStaticMeshComponent* GetBodyMesh() const { return BodyMesh; }

	UFUNCTION(BlueprintPure, Category = "Mob|Combat")
	bool IsLaserFiring() const { return AttackState == EEyeElementalAttackState::Firing; }

	UFUNCTION(BlueprintPure, Category = "Mob|Combat")
	EEyeElementalAttackState GetAttackState() const { return AttackState; }

protected:
	virtual void BeginPlay() override;

	/** Load the body and stone meshes from their soft references. */
	void LoadVisualAssets();

	/** Place the body, stone pivots and eye light for the current capsule size. */
	void ApplyVisualOffsets();

	void UpdateHover(float DeltaSeconds);
	void UpdateStoneOrbit(float DeltaSeconds);
	void UpdateCombat(float DeltaSeconds);
	void UpdateMovement(float DeltaSeconds, AActor* Target);

	/** Pick the player as target when it is inside detection range and visible. */
	void AcquireTarget();

	/** True when nothing blocks the eye-to-target line. */
	bool CanSeeTarget(const AActor* Target) const;

	bool IsTargetInRange(const AActor* Target) const;

	/** Smoothly turn the actor toward the target. */
	void FaceTarget(const AActor* Target, float DeltaSeconds, float TurnRateDegrees);

	/** World-space point where the beam leaves the eyeball surface. */
	FVector GetEyeSocketLocation(const AActor* Target) const;

	/** Aim point on the target (chest height). */
	static FVector GetTargetAimLocation(const AActor* Target);

	/** Trace the beam from the eye socket to the target. Returns the end point. */
	FVector TraceBeam(const AActor* Target) const;

	void StartCharging();
	void StartFiring();
	void StopFiring();
	void TickFiring(float DeltaSeconds);

	void SetEyeLightIntensity(float Intensity);

	/** Start or stop the Fab violet charge plume. */
	void SetChargePlasmaActive(bool bActive);

	/** Ramp the charge plume with the telegraph progress (0..1). */
	void UpdateChargePlasma(float ChargeAlpha);

	// ==================== COMPONENTS ====================

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Visual")
	TObjectPtr<USceneComponent> VisualRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Visual")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	/** Pivots at the eye center; rotating them orbits their stone child. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Visual")
	TArray<TObjectPtr<USceneComponent>> StonePivots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Visual")
	TArray<TObjectPtr<UStaticMeshComponent>> StoneMeshes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Visual")
	TObjectPtr<UPointLightComponent> EyeLight;

	/** Fab RocketThrusterExhaustFX violet plume used as the charge / muzzle plasma. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Visual")
	TObjectPtr<UNiagaraComponent> ChargePlasma;

	/** Spawned beam, owned by this actor and destroyed when firing stops. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Combat")
	TObjectPtr<AEyeElementalBeam> ActiveBeam;

	// ==================== ASSETS ====================

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mob|Visual")
	TSoftObjectPtr<UStaticMesh> BodyMeshAsset;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mob|Visual")
	TArray<TSoftObjectPtr<UStaticMesh>> StoneMeshAssets;

	// ==================== VISUAL TUNING ====================

	/** Body bottom height above the bottom of the capsule, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Visual", meta = (ClampMin = "0.0", ClampMax = "150.0"))
	float HoverBodyHeight = 55.0f;

	/** Authored eye-center height above the body mesh origin, in cm (Blender pivot). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Visual", meta = (ClampMin = "1.0"))
	float EyeModelHeight = 95.0f;

	/** Distance from the eye center to the eyeball surface along the aim direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Visual", meta = (ClampMin = "0.0"))
	float EyeForwardOffset = 74.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Visual", meta = (ClampMin = "0.0", ClampMax = "30.0"))
	float HoverBobAmplitude = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Visual", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float HoverBobFrequency = 0.42f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mob|Visual")
	TArray<FEyeStoneOrbitSettings> StoneOrbitSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mob|Visual")
	FLinearColor EyeLightColor = FLinearColor(1.0f, 0.05f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Visual", meta = (ClampMin = "0.0"))
	float EyeLightIdleIntensity = 4500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Visual", meta = (ClampMin = "0.0"))
	float EyeLightChargeIntensity = 70000.0f;

	// ==================== ATTACK TUNING ====================

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mob|Combat")
	TSubclassOf<AEyeElementalBeam> BeamClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Combat", meta = (ClampMin = "100.0"))
	float LaserRange = 2400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Combat", meta = (ClampMin = "0.1"))
	float ChargeSeconds = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Combat", meta = (ClampMin = "0.1"))
	float FireSeconds = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Combat", meta = (ClampMin = "0.0"))
	float RecoverySeconds = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Combat", meta = (ClampMin = "0.05"))
	float DamageInterval = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Combat", meta = (ClampMin = "1.0"))
	float BeamCoreRadius = 7.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|Combat", meta = (ClampMin = "1.0"))
	float BeamGlowRadius = 28.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|AI", meta = (ClampMin = "0.0"))
	float KeepDistanceMin = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|AI", meta = (ClampMin = "0.0"))
	float KeepDistanceMax = 1500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|AI", meta = (ClampMin = "10.0"))
	float TurnRateDegreesPerSecond = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mob|AI", meta = (ClampMin = "10.0"))
	float AimTurnRateDegreesPerSecond = 260.0f;

	// ==================== RUNTIME STATE ====================

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Combat")
	EEyeElementalAttackState AttackState = EEyeElementalAttackState::Idle;

	float StateTime = 0.0f;
	float CooldownRemaining = 0.0f;
	float DamageTickRemaining = 0.0f;
	float TargetMemoryRemaining = 0.0f;
	float TargetScanRemaining = 0.0f;
	float OrbitTime = 0.0f;
	bool bChargePlasmaActive = false;
};
