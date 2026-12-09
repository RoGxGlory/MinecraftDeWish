#pragma once

#include "CoreMinimal.h"
#include "MobCharacter.h"
#include "RockElementalCharacter.generated.h"

class UStaticMeshComponent;

/**
 * ARockElementalCharacter
 *
 * Static-mesh replacement for the Zombie. A slow, heavily armored boulder construct
 * that uses the generic mob state machine for wandering, chase and contact attacks.
 * The inherited skeletal mesh stays in place as a rig/collision carrier but is never
 * drawn; the visible body is a UStaticMeshComponent.
 */
UCLASS(BlueprintType, Blueprintable)
class MINECRAFTDEWISH_API ARockElementalCharacter : public AMobCharacter
{
	GENERATED_BODY()

public:
	ARockElementalCharacter();

	/** Visible boulder mesh (collision is handled by the character capsule). */
	UFUNCTION(BlueprintPure, Category = "Mob|Visual")
	UStaticMeshComponent* GetRockMesh() const { return RockMesh; }

	virtual void InitializeMob(EMobType InType, AWorldGenerator* InWorldGen) override;

protected:
	virtual void BeginPlay() override;

	/** Align the boulder with the bottom of the capsule and apply the authored yaw. */
	void ApplyRockVisualOffset();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mob|Visual")
	TObjectPtr<UStaticMeshComponent> RockMesh;

	/** Boulder static mesh; soft so it is only loaded when a Rock Elemental spawns. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mob|Visual")
	TSoftObjectPtr<UStaticMesh> RockMeshAsset;
};
