#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EyeElementalBeam.generated.h"

class UNiagaraComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * AEyeElementalBeam
 *
 * Purely cosmetic laser segment fired by AEyeElementalCharacter. It draws a white-hot
 * core cylinder, a wider magenta plasma sheath, muzzle and impact flares, two pulsing
 * point lights and an impact crackle Niagara system.
 *
 * Damage is owned by the elemental (server-authoritative); this actor never applies it.
 */
UCLASS(BlueprintType, NotBlueprintable)
class MINECRAFTDEWISH_API AEyeElementalBeam : public AActor
{
	GENERATED_BODY()

public:
	AEyeElementalBeam();

	/** Rebuild the beam between two world points. */
	void SetBeamSegment(const FVector& Start, const FVector& End, float InCoreRadius, float InGlowRadius);

	/** Show or hide the beam, its lights and its impact crackle. */
	void SetBeamActive(bool bActive);

	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TObjectPtr<UStaticMeshComponent> CoreBeam;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TObjectPtr<UStaticMeshComponent> GlowBeam;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TObjectPtr<UStaticMeshComponent> MuzzleFlare;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TObjectPtr<UStaticMeshComponent> ImpactFlare;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TObjectPtr<UPointLightComponent> MuzzleLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TObjectPtr<UPointLightComponent> ImpactLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TObjectPtr<UNiagaraComponent> ImpactPlasma;

	/** Full Fab violet plume repeated along the whole beam (dynamic length). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Beam")
	TArray<TObjectPtr<UNiagaraComponent>> BeamPlasmaSegments;

	/** Uniform scale of each plume segment. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Beam", meta = (ClampMin = "0.01"))
	float PlasmaSegmentScale = 0.8f;

private:
	/** Cached segment used by the pulse tick. */
	FVector StartPoint = FVector::ZeroVector;
	FVector EndPoint = FVector::ZeroVector;
	float CoreRadius = 7.0f;
	float GlowRadius = 30.0f;
	float BeamLength = 0.0f;
	float PulseTime = 0.0f;
	float PlasmaTime = 0.0f;
	bool bBeamActive = false;
	bool bImpactPlasmaActive = false;
};
