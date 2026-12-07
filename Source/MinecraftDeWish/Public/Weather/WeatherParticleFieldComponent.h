#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "WeatherParticleFieldComponent.generated.h"

/**
 * Lightweight instanced weather field used for rain and ash.
 *
 * Each instance is a thin camera-facing quad. Drops wrap inside a cylinder around the player.
 * The component lives on the world generator and is moved to the player every weather update.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MINECRAFTDEWISH_API UWeatherParticleFieldComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	UWeatherParticleFieldComponent();

	virtual void TickComponent(
		float DeltaTime,
		ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	/** Build the mesh, material, and deterministic drop set. Call after registration. */
	void InitializeField(
		int32 InCount,
		float InRadius,
		float InHeight,
		float InMinSpeed,
		float InMaxSpeed,
		float InWidth,
		float InLength,
		const FLinearColor& InColor,
		bool bInAsh,
		uint32 InSeed);

	/** Enable/disable rendering and movement. */
	void SetFieldActive(bool bActive);

private:
	struct FDrop
	{
		FVector Offset = FVector::ZeroVector;
		float Speed = 0.0f;
	};

	void UpdateDropTransform(int32 Index, const FVector& CameraLocation, bool bMarkRenderStateDirty);

	TArray<FDrop> Drops;
	TObjectPtr<UMaterialInstanceDynamic> FieldMaterial = nullptr;
	float Radius = 1500.0f;
	float Height = 1200.0f;
	float MinSpeed = 1800.0f;
	float MaxSpeed = 2600.0f;
	float Width = 3.0f;
	float Length = 90.0f;
	bool bAsh = false;
	bool bFieldActive = false;
	uint32 RandomSeed = 1;
};
