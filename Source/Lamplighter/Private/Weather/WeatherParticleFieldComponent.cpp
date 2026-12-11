#include "Weather/WeatherParticleFieldComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"

UWeatherParticleFieldComponent::UWeatherParticleFieldComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f / 30.0f;
	bAutoActivate = true;
	SetMobility(EComponentMobility::Movable);

	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	SetReceivesDecals(false);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UWeatherParticleFieldComponent::InitializeField(
	const int32 InCount,
	const float InRadius,
	const float InHeight,
	const float InMinSpeed,
	const float InMaxSpeed,
	const float InWidth,
	const float InLength,
	const FLinearColor& InColor,
	const bool bInAsh,
	const uint32 InSeed)
{
	Radius = FMath::Max(InRadius, 100.0f);
	Height = FMath::Max(InHeight, 100.0f);
	MinSpeed = FMath::Max(InMinSpeed, 1.0f);
	MaxSpeed = FMath::Max(InMaxSpeed, MinSpeed);
	Width = FMath::Max(InWidth, 0.5f);
	Length = FMath::Max(InLength, 1.0f);
	bAsh = bInAsh;
	RandomSeed = InSeed;

	UStaticMesh* PlaneMesh = LoadObject<UStaticMesh>(
		nullptr,
		TEXT("/Engine/BasicShapes/Cube.Cube"));
	SetStaticMesh(PlaneMesh);

	UMaterialInterface* GlowMaterial = LoadObject<UMaterialInterface>(
		nullptr,
		TEXT("/Game/LevelPrototyping/Interactable/JumpPad/Assets/Materials/M_GradientGlow.M_GradientGlow"));
	if (!GlowMaterial)
	{
		GlowMaterial = LoadObject<UMaterialInterface>(
			nullptr,
			TEXT("/Game/LevelPrototyping/Interactable/JumpPad/Assets/Materials/M_SimpleGlow.M_SimpleGlow"));
	}
	if (GlowMaterial)
	{
		GlowMaterial->CheckMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		FieldMaterial = UMaterialInstanceDynamic::Create(GlowMaterial, this);
		if (FieldMaterial)
		{
			FieldMaterial->SetVectorParameterValue(FName("Col"), InColor);
			FieldMaterial->SetVectorParameterValue(FName("Color"), InColor);
			FieldMaterial->SetScalarParameterValue(FName("Blend"), bInAsh ? 0.30f : 0.45f);
			SetMaterial(0, FieldMaterial);
		}
	}
	SetBoundsScale(4.0f);

	UE_LOG(LogTemp, Display,
		TEXT("WeatherField init: mesh=%s material=%s count=%d ash=%s"),
		PlaneMesh ? *PlaneMesh->GetName() : TEXT("MISSING"),
		GlowMaterial ? *GlowMaterial->GetName() : TEXT("MISSING"),
		InCount,
		bInAsh ? TEXT("true") : TEXT("false"));

	ClearInstances();
	Drops.Reset();
	Drops.Reserve(FMath::Max(InCount, 0));

	FRandomStream Random(static_cast<int32>(InSeed));
	for (int32 Index = 0; Index < InCount; ++Index)
	{
		FDrop Drop;
		const float Angle = Random.FRandRange(0.0f, 2.0f * PI);
		const float Radial = FMath::Sqrt(Random.FRand()) * Radius;
		Drop.Offset = FVector(
			FMath::Cos(Angle) * Radial,
			FMath::Sin(Angle) * Radial,
			Random.FRandRange(0.0f, Height));
		Drop.Speed = Random.FRandRange(MinSpeed, MaxSpeed);
		Drops.Add(Drop);

		const FTransform Transform(
			FRotator::ZeroRotator,
			Drop.Offset,
			FVector(Width / 100.0f, Width / 100.0f, Length / 100.0f));
		AddInstance(Transform, /*bWorldSpace=*/false);
	}

	SetVisibility(false, true);
	SetComponentTickEnabled(false);
	MarkRenderStateDirty();
}

void UWeatherParticleFieldComponent::SetFieldActive(const bool bActive)
{
	if (bFieldActive == bActive)
	{
		return;
	}
	bFieldActive = bActive;
	SetVisibility(bActive, true);
	SetComponentTickEnabled(bActive);
	UE_LOG(LogTemp, Display, TEXT("WeatherField %s active=%s"),
		*GetName(), bActive ? TEXT("true") : TEXT("false"));
}

void UWeatherParticleFieldComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Drops.IsEmpty())
	{
		return;
	}

	FVector CameraLocation = GetComponentLocation() + FVector(0, 0, 150.0f);
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (const APlayerCameraManager* Camera = PC->PlayerCameraManager)
		{
			CameraLocation = Camera->GetCameraLocation();
		}
	}

	const float DriftX = bAsh ? 30.0f * DeltaTime : 0.0f;
	const float DriftY = bAsh ? 12.0f * DeltaTime : 0.0f;
	for (int32 Index = 0; Index < Drops.Num(); ++Index)
	{
		FDrop& Drop = Drops[Index];
		Drop.Offset.Z -= Drop.Speed * DeltaTime;
		if (Drop.Offset.Z < -200.0f)
		{
			Drop.Offset.Z += Height + 400.0f;
			if (bAsh)
			{
				Drop.Offset.X = FMath::Fmod(Drop.Offset.X + 300.0f, Radius * 2.0f) - Radius;
				Drop.Offset.Y = FMath::Fmod(Drop.Offset.Y + 120.0f, Radius * 2.0f) - Radius;
			}
		}
		Drop.Offset.X += DriftX;
		Drop.Offset.Y += DriftY;
		if (bAsh && Drop.Offset.SizeSquared2D() > Radius * Radius)
		{
			Drop.Offset.X = -Drop.Offset.X;
			Drop.Offset.Y = -Drop.Offset.Y;
		}

		UpdateDropTransform(Index, CameraLocation, Index == Drops.Num() - 1);
	}
}

void UWeatherParticleFieldComponent::UpdateDropTransform(
	const int32 Index,
	const FVector& CameraLocation,
	const bool bMarkRenderStateDirty)
{
	if (!Drops.IsValidIndex(Index))
	{
		return;
	}

	const FVector WorldDrop = GetComponentLocation() + Drops[Index].Offset;
	const float Yaw = (CameraLocation - WorldDrop).Rotation().Yaw;
	const FTransform Transform(
		FRotator(0.0f, Yaw, 0.0f),
		Drops[Index].Offset,
		FVector(Width / 100.0f, Width / 100.0f, Length / 100.0f));

	UpdateInstanceTransform(
		Index,
		Transform,
		/*bWorldSpace=*/false,
		/*bMarkRenderStateDirty=*/bMarkRenderStateDirty,
		/*bTeleport=*/true);
}
