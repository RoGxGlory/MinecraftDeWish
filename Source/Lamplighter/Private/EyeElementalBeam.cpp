#include "EyeElementalBeam.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

AEyeElementalBeam::AEyeElementalBeam()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(
		TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CoreMaterial(
		TEXT("/Game/Characters/Mobs/Elementals/Materials/M_EyeLaser_Core.M_EyeLaser_Core"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowMaterial(
		TEXT("/Game/Characters/Mobs/Elementals/Materials/M_EyeLaser_Glow.M_EyeLaser_Glow"));

	CoreBeam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreBeam"));
	CoreBeam->SetupAttachment(Root);
	CoreBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreBeam->SetGenerateOverlapEvents(false);
	CoreBeam->SetCanEverAffectNavigation(false);
	CoreBeam->SetCastShadow(false);
	if (CylinderMesh.Succeeded())
	{
		CoreBeam->SetStaticMesh(CylinderMesh.Object);
	}
	if (CoreMaterial.Succeeded())
	{
		CoreBeam->SetMaterial(0, CoreMaterial.Object);
	}

	GlowBeam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlowBeam"));
	GlowBeam->SetupAttachment(Root);
	GlowBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GlowBeam->SetGenerateOverlapEvents(false);
	GlowBeam->SetCanEverAffectNavigation(false);
	GlowBeam->SetCastShadow(false);
	if (CylinderMesh.Succeeded())
	{
		GlowBeam->SetStaticMesh(CylinderMesh.Object);
	}
	if (GlowMaterial.Succeeded())
	{
		GlowBeam->SetMaterial(0, GlowMaterial.Object);
	}

	MuzzleFlare = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MuzzleFlare"));
	MuzzleFlare->SetupAttachment(Root);
	MuzzleFlare->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MuzzleFlare->SetGenerateOverlapEvents(false);
	MuzzleFlare->SetCanEverAffectNavigation(false);
	MuzzleFlare->SetCastShadow(false);
	if (SphereMesh.Succeeded())
	{
		MuzzleFlare->SetStaticMesh(SphereMesh.Object);
	}
	if (CoreMaterial.Succeeded())
	{
		MuzzleFlare->SetMaterial(0, CoreMaterial.Object);
	}
	MuzzleFlare->SetRelativeScale3D(FVector(0.14f));

	ImpactFlare = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImpactFlare"));
	ImpactFlare->SetupAttachment(Root);
	ImpactFlare->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImpactFlare->SetGenerateOverlapEvents(false);
	ImpactFlare->SetCanEverAffectNavigation(false);
	ImpactFlare->SetCastShadow(false);
	if (SphereMesh.Succeeded())
	{
		ImpactFlare->SetStaticMesh(SphereMesh.Object);
	}
	if (GlowMaterial.Succeeded())
	{
		ImpactFlare->SetMaterial(0, GlowMaterial.Object);
	}
	ImpactFlare->SetRelativeScale3D(FVector(0.45f));

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(Root);
	MuzzleLight->SetMobility(EComponentMobility::Movable);
	MuzzleLight->SetLightColor(FLinearColor(1.0f, 0.08f, 0.55f));
	MuzzleLight->SetIntensity(9000.0f);
	MuzzleLight->SetAttenuationRadius(700.0f);
	MuzzleLight->SetCastShadows(false);

	ImpactLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ImpactLight"));
	ImpactLight->SetupAttachment(Root);
	ImpactLight->SetMobility(EComponentMobility::Movable);
	ImpactLight->SetLightColor(FLinearColor(1.0f, 0.05f, 0.45f));
	ImpactLight->SetIntensity(45000.0f);
	ImpactLight->SetAttenuationRadius(1300.0f);
	ImpactLight->SetCastShadows(false);

	// Impact crackle: cheap lightning burst at the hit point.
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> ImpactPlasmaSystem(
		TEXT("/Game/ThirdPerson/VFX/NS_LightningStatic.NS_LightningStatic"));
	ImpactPlasma = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ImpactPlasma"));
	ImpactPlasma->SetupAttachment(Root);
	ImpactPlasma->SetAutoActivate(false);
	ImpactPlasma->SetRelativeScale3D(FVector(0.55f));
	if (ImpactPlasmaSystem.Succeeded())
	{
		ImpactPlasma->SetAsset(ImpactPlasmaSystem.Object);
	}

	// Full Fab RocketThrusterExhaustFX violet plume, repeated along the eye-to-hit line.
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> BeamPlasmaSystem(
		TEXT("/Game/Characters/Mobs/Elementals/VFX/NS_EyeLaserBeam.NS_EyeLaserBeam"));
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UNiagaraComponent* Segment = CreateDefaultSubobject<UNiagaraComponent>(
			*FString::Printf(TEXT("BeamPlasma_%d"), Index));
		Segment->SetupAttachment(Root);
		Segment->SetAutoActivate(false);
		Segment->SetCastShadow(false);
		if (BeamPlasmaSystem.Succeeded())
		{
			Segment->SetAsset(BeamPlasmaSystem.Object);
		}
		BeamPlasmaSegments.Add(Segment);
	}

	SetActorHiddenInGame(true);
}

void AEyeElementalBeam::SetBeamSegment(
	const FVector& Start,
	const FVector& End,
	const float InCoreRadius,
	const float InGlowRadius)
{
	StartPoint = Start;
	EndPoint = End;
	CoreRadius = FMath::Max(InCoreRadius, 0.5f);
	GlowRadius = FMath::Max(InGlowRadius, CoreRadius);

	const FVector Delta = End - Start;
	BeamLength = FMath::Max(Delta.Size(), 1.0f);
	const FVector Direction = Delta / BeamLength;
	const FVector MidPoint = (Start + End) * 0.5f;
	const FRotator BeamRotation = FRotationMatrix::MakeFromZ(Direction).Rotator();

	SetActorLocationAndRotation(MidPoint, BeamRotation, false, nullptr, ETeleportType::TeleportPhysics);

	const float RadiusScale = CoreRadius / 50.0f;
	const float GlowScale = GlowRadius / 50.0f;
	const float LengthScale = BeamLength / 100.0f;
	CoreBeam->SetRelativeScale3D(FVector(RadiusScale, RadiusScale, LengthScale));
	GlowBeam->SetRelativeScale3D(FVector(GlowScale, GlowScale, LengthScale));

	// The flares are spheres; keep them at the exact endpoints.
	MuzzleFlare->SetWorldLocation(Start);
	ImpactFlare->SetWorldLocation(End);
	MuzzleLight->SetWorldLocation(Start);
	ImpactLight->SetWorldLocation(End);
	ImpactPlasma->SetWorldLocation(End);

	if (BeamPlasmaSegments.Num() > 0)
	{
		// The plume emits along its local -X; point that along the beam and repeat the
		// full system at even intervals so the effect covers the whole distance.
		const FRotator PlasmaRotation = FRotationMatrix::MakeFromX(-Direction).Rotator();
		const int32 SegmentCount = BeamPlasmaSegments.Num();
		for (int32 Index = 0; Index < SegmentCount; ++Index)
		{
			if (UNiagaraComponent* Segment = BeamPlasmaSegments[Index])
			{
				const float Fraction = (static_cast<float>(Index) + 0.5f) / static_cast<float>(SegmentCount);
				const FVector SegmentLocation = Start + Direction * (BeamLength * Fraction);
				Segment->SetWorldLocationAndRotation(SegmentLocation, PlasmaRotation);
				Segment->SetWorldScale3D(FVector(FMath::Max(PlasmaSegmentScale, 0.01f)));
			}
		}
	}
}

void AEyeElementalBeam::SetBeamActive(const bool bActive)
{
	bBeamActive = bActive;
	SetActorHiddenInGame(!bActive);
	SetActorTickEnabled(bActive);

	if (MuzzleLight)
	{
		MuzzleLight->SetVisibility(bActive);
	}
	if (ImpactLight)
	{
		ImpactLight->SetVisibility(bActive);
	}

	if (ImpactPlasma)
	{
		if (bActive)
		{
			ImpactPlasma->Activate(true);
			bImpactPlasmaActive = true;
		}
		else
		{
			ImpactPlasma->Deactivate();
			bImpactPlasmaActive = false;
		}
	}

	for (UNiagaraComponent* Segment : BeamPlasmaSegments)
	{
		if (!Segment)
		{
			continue;
		}

		if (bActive)
		{
			Segment->Activate(true);
		}
		else
		{
			Segment->Deactivate();
		}
	}

	if (bActive)
	{
		PulseTime = 0.0f;
		PlasmaTime = 0.0f;
	}
}

void AEyeElementalBeam::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bBeamActive)
	{
		return;
	}

	PulseTime += DeltaSeconds;
	PlasmaTime += DeltaSeconds;
	const float Pulse = 1.0f + 0.07f * FMath::Sin(PulseTime * 47.0f);
	const float Flicker = 0.9f + 0.1f * FMath::Sin(PulseTime * 91.0f);

	if (MuzzleLight)
	{
		MuzzleLight->SetIntensity(9000.0f * Flicker);
	}
	if (ImpactLight)
	{
		ImpactLight->SetIntensity(45000.0f * Pulse);
	}
	if (ImpactFlare)
	{
		ImpactFlare->SetRelativeScale3D(FVector(0.45f * Pulse));
	}
}
