#include "RockElementalCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

ARockElementalCharacter::ARockElementalCharacter()
{
	// The generic mob timers drive AI; no per-frame tick is needed.
	PrimaryActorTick.bCanEverTick = false;
	MobType = EMobType::RockElemental;

	RockMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RockBody"));
	RockMesh->SetupAttachment(GetCapsuleComponent());
	RockMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RockMesh->SetGenerateOverlapEvents(false);
	RockMesh->SetCanEverAffectNavigation(false);
	RockMesh->SetCastShadow(true);
	RockMesh->SetRelativeRotation(FRotator(0.0f, MeshYawOffsetDegrees, 0.0f));

	// Keep the inherited skeletal mesh hidden: it carries no authored animation for this mob.
	if (USkeletalMeshComponent* SkeletalMesh = GetMesh())
	{
		SkeletalMesh->SetVisibility(false, true);
		SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SkeletalMesh->SetCastShadow(false);
	}

	RockMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Characters/Mobs/Elementals/SM_RockElemental.SM_RockElemental")));

	ApplyRockVisualOffset();
}

void ARockElementalCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (RockMesh && RockMesh->GetStaticMesh() == nullptr && !RockMeshAsset.IsNull())
	{
		if (UStaticMesh* LoadedMesh = RockMeshAsset.LoadSynchronous())
		{
			RockMesh->SetStaticMesh(LoadedMesh);
		}
	}

	ApplyRockVisualOffset();
}

void ARockElementalCharacter::InitializeMob(EMobType InType, AWorldGenerator* InWorldGen)
{
	Super::InitializeMob(InType, InWorldGen);

	// The boulder is wider and taller than the humanoid capsule the base class assumes.
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCapsuleHalfHeight(100.0f);
		Capsule->SetCapsuleRadius(55.0f);
	}

	ApplyRockVisualOffset();
}

void ARockElementalCharacter::ApplyRockVisualOffset()
{
	if (!RockMesh)
	{
		return;
	}

	const float HalfHeight = GetCapsuleComponent()
		? GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		: 90.0f;

	RockMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -HalfHeight));
	RockMesh->SetRelativeRotation(FRotator(0.0f, MeshYawOffsetDegrees, 0.0f));
}
