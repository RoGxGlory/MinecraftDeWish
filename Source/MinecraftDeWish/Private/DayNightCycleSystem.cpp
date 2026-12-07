#include "DayNightCycleSystem.h"
#include "Components/LightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "CelestialVaultDaySequenceActor.h"
#include "Engine/Scene.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Actor.h"
#include "WorldGenerator.h"
#include "Weather/WeatherParticleFieldComponent.h"
#include "Simulation/WorldSimulationSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

DEFINE_LOG_CATEGORY_STATIC(LogMinecraftDeWish, Log, All);

namespace
{
	TAutoConsoleVariable<int32> CVarForceWeatherVisuals(
		TEXT("mdw.Env.ForceWeatherVisuals"),
		0,
		TEXT("Force rain/ash particles even when the player is covered (visual diagnostics)."),
		ECVF_Default);
}

// Static per-state parameter table
static FWeatherStateParams MakeWeatherParams(
	float FogDensity, float Visibility, float Ambient, float Wetness,
	float Dust, float Rain, float Ash, float Aggro, float SpawnRate,
	float DurMin, float DurMax)
{
	FWeatherStateParams P;
	P.FogDensity = FogDensity;
	P.VisibilityBlocks = Visibility;
	P.AmbientLightFactor = Ambient;
	P.SurfaceWetness = Wetness;
	P.ParticleSpawnDust = Dust;
	P.RainParticleRate = Rain;
	P.AshParticleRate = Ash;
	P.MobAggression = Aggro;
	P.MobSpawnRate = SpawnRate;
	P.DurationMinSeconds = DurMin;
	P.DurationMaxSeconds = DurMax;
	return P;
}

UDayNightCycleSystem::UDayNightCycleSystem()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f; // 10 Hz is sufficient
}

void UDayNightCycleSystem::BeginPlay()
{
	Super::BeginPlay();
	if (UWorld* World = GetWorld())
	{
		if (UWorldSimulationSubsystem* Simulation = World->GetSubsystem<UWorldSimulationSubsystem>())
		{
			Simulation->RegisterCadenceReceiver(ELegacySimulationProbe::DayNight, this);
		}
	}
	float StartTimeOverride = 0.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("StartTime="), StartTimeOverride))
	{
		SetTimeOfDay(StartTimeOverride);
	}
	bWasDay = IsDay();

	// Initialize interpolated values from the current (default Overcast) state
	FWeatherStateParams P = GetWeatherParams(CurrentWeather);
	CurrentFogDensity = P.FogDensity;
	CurrentAmbientLightFactor = P.AmbientLightFactor;
	CurrentSurfaceWetness = P.SurfaceWetness;
	CurrentMobSpawnRateMultiplier = P.MobSpawnRate;
	CurrentMobAggressionMultiplier = P.MobAggression;

	// Set initial weather timer
	WeatherTimeRemaining = FMath::FRandRange(P.DurationMinSeconds, P.DurationMaxSeconds);

	ResolveEnvironmentActors();
	CreateEffectComponents();
	UpdateEffects();
}

void UDayNightCycleSystem::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UDayNightCycleSystem::TickComponent);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (UWorld* World = GetWorld())
	{
		if (UWorldSimulationSubsystem* Simulation = World->GetSubsystem<UWorldSimulationSubsystem>())
		{
			if (!Simulation->ShouldRunLegacyCadence(ELegacySimulationProbe::DayNight))
			{
				return;
			}
			Simulation->RecordLegacyExecution(ELegacySimulationProbe::DayNight);
		}
	}

	AdvanceSimulation(DeltaTime);
}

void UDayNightCycleSystem::HandleSimulationCadence(
	const ELegacySimulationProbe Probe,
	const double StepSeconds)
{
	if (Probe == ELegacySimulationProbe::DayNight)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(UDayNightCycleSystem::HandleSimulationCadence);
		AdvanceSimulation(static_cast<float>(StepSeconds));
	}
}

void UDayNightCycleSystem::AdvanceSimulation(const float DeltaTime)
{
	if (bPauseCycle)
	{
		// Still update weather transitions even when paused? Keep transition running.
	}

	ElapsedSeconds += DeltaTime;

	// Advance time
	if (!bPauseCycle)
	{
		const float TimeStep = DeltaTime / CycleDurationSeconds;
		const float PrevTime = TimeOfDay;
		TimeOfDay += TimeStep;

		// Handle day rollover
		if (TimeOfDay >= 1.0f)
		{
			TimeOfDay -= 1.0f;
			DayCount++;
			UE_LOG(LogMinecraftDeWish, Log, TEXT("DayNightCycle: Day %d has begun."), DayCount);
		}

		// Detect day/night transitions. The weather deliberately does NOT re-roll here:
		// it runs its own timer so rain, fog or ash can happen at any hour.
		const bool bCurrentlyDay = IsDay();
		if (bCurrentlyDay != bWasDay)
		{
			bWasDay = bCurrentlyDay;
			OnTimeChanged.Broadcast(TimeOfDay, bCurrentlyDay);

			UE_LOG(LogMinecraftDeWish, Log, TEXT("DayNightCycle: %s (Day %d, Time: %.3f)"),
				bCurrentlyDay ? TEXT("SUNRISE") : TEXT("SUNSET"), DayCount, TimeOfDay);
		}
	}

	UpdateSunRotation();
	UpdateWeather(DeltaTime);
}

void UDayNightCycleSystem::ResolveEnvironmentActors()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Epic's Celestial Vault (UE 5.8) is a complete environment: sun, moon, atmosphere,
	// sky light, height fog, volumetric clouds and a star field. When it is present it owns
	// those systems, and this component only drives its clock plus the weather fog override.
	for (TActorIterator<ACelestialVaultDaySequenceActor> It(World); It; ++It)
	{
		VaultActor = *It;
		break;
	}

	if (VaultActor)
	{
		SkyAtmosphereComponent = VaultActor->SkyAtmosphereComponent;
		SkyLightComponent = VaultActor->SkyLightComponent;
		HeightFogComponent = VaultActor->ExponentialHeightFogComponent;

		// The simulation clock is authoritative (ADR-0020), so the vault must not run its own.
		VaultActor->SetRunDayCycle(false);
		LastVaultHours = GetHours24();
		VaultActor->SetTimeOfDay(LastVaultHours);

		// The day sequence rewrites fog properties on every update; re-apply the weather after it.
		VaultActor->GetOnDaySequenceUpdate().AddUObject(
			this, &UDayNightCycleSystem::OnVaultSequenceUpdate);

		// Project-level star/deep-sky look: brighter, slightly larger stars than the plugin
		// defaults, which are tuned for physical night exposure.
		if (UMaterialInterface* StarMaterial = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Weather/MI_MdwStars.MI_MdwStars")))
		{
			if (VaultActor->StarsComponent)
			{
				VaultActor->StarsComponent->SetMaterial(0, StarMaterial);
			}
		}
		if (UMaterialInterface* DeepSkyMaterial = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Weather/MI_MdwDeepSky.MI_MdwDeepSky")))
		{
			if (VaultActor->DeepSkyComponent)
			{
				VaultActor->DeepSkyComponent->SetMaterial(0, DeepSkyMaterial);
			}
		}

		// The vault ships its own unbound post-process volume whose auto-exposure spans -2..20 EV.
		// Both volumes blend, and that was winning over the level's fixed exposure, so the night
		// scene was exposed like daylight. ApplyExposure pins both volumes to one fixed EV100.
		ApplyExposure(DayExposureEV100);

		// Disable the legacy standalone environment actors so the level does not render
		// two suns, two sky lights or two fog layers on top of the vault.
		int32 DisabledActors = 0;
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			// SetActorHiddenInGame does not switch a light off; zero the intensity too.
			if (ULightComponent* LegacySun = It->GetLightComponent())
			{
				LegacySun->SetIntensity(0.0f);
				LegacySun->SetVisibility(false);
			}
			It->SetActorHiddenInGame(true);
			++DisabledActors;
		}
		for (TActorIterator<ASkyLight> It(World); It; ++It)
		{
			if (USkyLightComponent* LegacySkyLight = It->GetLightComponent())
			{
				LegacySkyLight->SetIntensity(0.0f);
				LegacySkyLight->SetVisibility(false);
			}
			It->SetActorHiddenInGame(true);
			++DisabledActors;
		}
		for (TActorIterator<ASkyAtmosphere> It(World); It; ++It)
		{
			if (USkyAtmosphereComponent* LegacyAtmosphere = It->GetComponent())
			{
				LegacyAtmosphere->SetVisibility(false);
			}
			It->SetActorHiddenInGame(true);
			++DisabledActors;
		}
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			if (UExponentialHeightFogComponent* LegacyFog = It->GetComponent())
			{
				LegacyFog->SetVisibility(false);
			}
			It->SetActorHiddenInGame(true);
			++DisabledActors;
		}
		for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
		{
			if (UVolumetricCloudComponent* LegacyClouds = It->FindComponentByClass<UVolumetricCloudComponent>())
			{
				LegacyClouds->SetVisibility(false);
			}
			It->SetActorHiddenInGame(true);
			++DisabledActors;
		}

		UE_LOG(LogMinecraftDeWish, Display,
			TEXT("DayNight: Celestial Vault (%s) owns the sky; legacy environment actors disabled: %d."),
			*VaultActor->GetName(),
			DisabledActors);
	}

	if (!VaultActor && !SunLightActor)
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			SunLightActor = *It;
			break;
		}
	}

	if (!VaultActor && !SkyLightActor)
	{
		for (TActorIterator<ASkyLight> It(World); It; ++It)
		{
			SkyLightActor = *It;
			SkyLightComponent = It->GetLightComponent();
			break;
		}
	}

	if (!VaultActor && !HeightFogActor)
	{
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			HeightFogActor = *It;
			HeightFogComponent = It->GetComponent();
			break;
		}
	}

	if (!VaultActor && !SkyAtmosphereActor)
	{
		for (TActorIterator<ASkyAtmosphere> It(World); It; ++It)
		{
			SkyAtmosphereActor = *It;
			SkyAtmosphereComponent = It->GetComponent();
			break;
		}
	}

	if (SkyAtmosphereComponent && !VaultActor)
	{
		// The shipped map carries a magenta Rayleigh color (green channel = 0), which renders a
		// permanent pink sky. Restore a physically plausible blue atmosphere at runtime.
		SkyAtmosphereComponent->SetRayleighScatteringScale(0.0331f);
		SkyAtmosphereComponent->SetRayleighScattering(FLinearColor(0.175f, 0.410f, 1.0f));
		SkyAtmosphereComponent->SetMieScatteringScale(0.003996f);
		SkyAtmosphereComponent->SetMieScattering(FLinearColor(1.0f, 1.0f, 1.0f));
	}

	bool bHasSkyAtmosphere = false;
	for (TActorIterator<ASkyAtmosphere> It(World); It; ++It)
	{
		bHasSkyAtmosphere = true;
		break;
	}

	if (bHasSkyAtmosphere || VaultActor)
	{
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			UStaticMeshComponent* MeshComponent = It->GetStaticMeshComponent();
			const UStaticMesh* Mesh = MeshComponent ? MeshComponent->GetStaticMesh() : nullptr;
			if (Mesh && Mesh->GetName().Contains(TEXT("SkySphere")))
			{
				// The vault brings its own deep sky; without it the sphere is a static
				// placeholder that we simply hide rather than drive.
				It->SetActorHiddenInGame(true);
				UE_LOG(LogMinecraftDeWish, Display,
					TEXT("DayNight: legacy sky sphere (%s) hidden."), *It->GetName());
				break;
			}
		}
	}

	if (RainNiagaraSystem.IsNull())
	{
		RainNiagaraSystem = TSoftObjectPtr<UNiagaraSystem>(
			FSoftObjectPath(TEXT("/Game/Weather/NS_Rain.NS_Rain")));
	}
	if (AshNiagaraSystem.IsNull())
	{
		AshNiagaraSystem = TSoftObjectPtr<UNiagaraSystem>(
			FSoftObjectPath(TEXT("/Game/Weather/NS_AshStorm.NS_AshStorm")));
	}

	UE_LOG(LogMinecraftDeWish, Display,
		TEXT("DayNight environment: sun=%s sky=%s fog=%s rain=%s ash=%s"),
		SunLightActor ? *SunLightActor->GetName() : TEXT("MISSING"),
		SkyLightActor ? *SkyLightActor->GetName() : TEXT("MISSING"),
		HeightFogActor ? *HeightFogActor->GetName() : TEXT("MISSING"),
		RainNiagaraSystem.IsNull() ? TEXT("MISSING") : TEXT("set"),
		AshNiagaraSystem.IsNull() ? TEXT("MISSING") : TEXT("set"));
}

FLinearColor UDayNightCycleSystem::GetSunColor() const
{
	if (IsNight())
	{
		return FLinearColor(0.16f, 0.24f, 0.48f);
	}

	const float DistanceToHorizon = FMath::Min(TimeOfDay, FMath::Abs(TimeOfDay - 0.5f));
	const float Warmth = FMath::Clamp(1.0f - DistanceToHorizon / 0.10f, 0.0f, 1.0f);
	return FMath::Lerp(
		FLinearColor(1.0f, 0.96f, 0.86f),
		FLinearColor(1.0f, 0.42f, 0.16f),
		Warmth);
}

void UDayNightCycleSystem::UpdateSunRotation()
{
	if (VaultActor)
	{
		// The vault computes sun, moon, atmosphere and clouds from its own ephemeris; we only
		// need to feed it the authoritative simulation time.
		const float Hours = GetHours24();
		if (LastVaultHours < 0.0f || FMath::Abs(Hours - LastVaultHours) > (1.0f / 60.0f))
		{
			LastVaultHours = Hours;
			VaultActor->SetTimeOfDay(Hours);

			// The vault keeps its directional sun at full intensity even after the ephemeris
			// pushes it below the horizon, which lights the world as if it were daytime. Fade it
			// out with the sun elevation so night really is dark.
			const float Elevation = VaultActor->SunLightComponent
				? -VaultActor->SunLightComponent->GetComponentRotation().Pitch
				: 0.0f;
			const float DayFactor = FMath::Clamp((Elevation + 3.0f) / 12.0f, 0.0f, 1.0f);

			if (UDirectionalLightComponent* SunComponent = VaultActor->SunLightComponent)
			{
				const float SunFade = FMath::Clamp(Elevation / 8.0f, 0.0f, 1.0f);
				// Weather dims the sun (overcast, rain, fog, ash) independently of the clock.
				const float WeatherDim = FMath::Clamp(CurrentAmbientLightFactor, 0.05f, 1.0f);
				SunComponent->SetIntensity(VaultActor->SunLightIntensity * SunFade * WeatherDim);
			}

			// Physical moonlight (0.1 lux) leaves the world pitch black; use a stylised value
			// while the sun is down so the night stays readable, as in a shader pack.
			if (UDirectionalLightComponent* MoonComponent = VaultActor->MoonLightComponent)
			{
				MoonComponent->SetIntensity(FMath::Lerp(NightMoonLightIntensity, 0.0f, DayFactor));
			}

			// Volumetric clouds are lit by the sun and would hide the star field at night.
			if (UVolumetricCloudComponent* CloudComponent =
				VaultActor->FindComponentByClass<UVolumetricCloudComponent>())
			{
				CloudComponent->SetVisibility(DayFactor > 0.05f);
			}

			ApplyExposure(FMath::Lerp(NightExposureEV100, DayExposureEV100, DayFactor));
		}
		return;
	}

	if (!SunLightActor)
	{
		return;
	}

	// Keep the directional light on a legal day arc. Without the clamp, night wraps the pitch
	// below the horizon and the SkyAtmosphere can white-out the frame.
	const float SolarAngle = TimeOfDay * 2.0f * PI;
	const float Pitch = FMath::Min(-FMath::Sin(SolarAngle) * 90.0f, 0.0f);
	const float Yaw = FMath::Fmod(TimeOfDay * 360.0f - 90.0f, 360.0f);
	SunLightActor->SetActorRotation(FRotator(Pitch, Yaw, 0.0f));

	const bool bSunVisible = IsDay() && GetSkyLightIntensity() > 0.01f;
	const float SunIntensity = bSunVisible ? 3.5f * GetSkyLightIntensity() : 0.0f;
	const FLinearColor SunColor = GetSunColor();
	TArray<UActorComponent*> LightComps;
	SunLightActor->GetComponents(ULightComponent::StaticClass(), LightComps);
	for (UActorComponent* Comp : LightComps)
	{
		if (ULightComponent* Light = Cast<ULightComponent>(Comp))
		{
			Light->SetVisibility(bSunVisible);
			Light->SetIntensity(SunIntensity);
			Light->SetLightColor(SunColor, /*bSRGB=*/false);
		}
	}

	if (SkyLightComponent)
	{
		SkyLightComponent->SetIntensity(FMath::Max(0.08f, GetSkyLightIntensity() * 1.2f));
		SkyLightComponent->SetLightColor(
			IsNight()
				? FLinearColor(0.22f, 0.30f, 0.52f)
				: FLinearColor(1.0f, 1.0f, 1.0f));
	}
}

void UDayNightCycleSystem::OnVaultSequenceUpdate()
{
	// Broadcast right after the day sequence evaluated its tracks, so the weather values
	// written here are the ones used for the frame that is about to render.
	ApplyFogToComponent();
}

void UDayNightCycleSystem::ApplyExposure(const float EV100)
{
	TArray<FPostProcessSettings*> Volumes;

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<APostProcessVolume> It(World); It; ++It)
		{
			Volumes.Add(&It->Settings);
		}
	}
	if (VaultActor && VaultActor->GlobalPostProcessVolume)
	{
		Volumes.Add(&VaultActor->GlobalPostProcessVolume->Settings);
	}

	for (FPostProcessSettings* Settings : Volumes)
	{
		if (!Settings)
		{
			continue;
		}
		// Eye adaptation is disabled when Min == Max, which gives a stable, art-directed look.
		Settings->bOverride_AutoExposureMinBrightness = true;
		Settings->bOverride_AutoExposureMaxBrightness = true;
		Settings->AutoExposureMinBrightness = EV100;
		Settings->AutoExposureMaxBrightness = EV100;
	}
}

float UDayNightCycleSystem::GetHours24() const
{
	// TimeOfDay 0.0 == 06:00, 0.25 == 12:00, 0.5 == 18:00, 0.75 == 00:00.
	return FMath::Fmod(TimeOfDay * 24.0f + 6.0f, 24.0f);
}

void UDayNightCycleSystem::ApplyFogToComponent()
{
	if (!HeightFogComponent)
	{
		return;
	}

	float Density = 0.002f + FMath::Square(CurrentFogDensity) * 0.30f;
	if (IsNight())
	{
		Density *= 1.4f;
	}

	// Slow, weather-independent drift so fog banks form and dissipate on their own, at any
	// hour, instead of being a flat per-state constant.
	if (FogVariation > 0.0f)
	{
		const float NoiseA = FMath::Sin(ElapsedSeconds * 0.11f);
		const float NoiseB = FMath::Sin(ElapsedSeconds * 0.037f + 2.1f);
		const float Noise = 0.5f + 0.25f * (NoiseA + NoiseB);
		Density *= FMath::Max(0.0f, 1.0f + FogVariation * (Noise - 0.5f) * 2.0f);
	}

	const float PreviousDensity = HeightFogComponent->FogDensity;
	HeightFogComponent->SetFogDensity(Density);
	HeightFogComponent->SetFogHeightFalloff(0.05f);
	HeightFogComponent->SetStartDistance(0.0f);
	HeightFogComponent->SetFogMaxOpacity(1.0f);

	// With the vault, the day sequence art-directs the fog colour per time of day; only the
	// density belongs to the weather system. Without it, we own the colour too.
	if (!VaultActor)
	{
		FLinearColor FogColor = IsNight()
			? FLinearColor(0.025f, 0.035f, 0.065f)
			: FLinearColor(0.34f, 0.41f, 0.50f);
		if (CurrentWeather == EWeatherState::Rain)
		{
			FogColor = FLinearColor(0.16f, 0.19f, 0.23f);
		}
		else if (CurrentWeather == EWeatherState::AshStorm)
		{
			FogColor = FLinearColor(0.20f, 0.16f, 0.13f);
		}
		else if (CurrentWeather == EWeatherState::Fog)
		{
			FogColor = FLinearColor(0.46f, 0.50f, 0.55f);
		}
		HeightFogComponent->SetFogInscatteringColor(FogColor);
	}

	if (!FMath::IsNearlyEqual(PreviousDensity, Density, 0.005f))
	{
		UE_LOG(LogMinecraftDeWish, Display,
			TEXT("Fog density %.3f -> %.3f (weather weight %.2f, night=%s, mobility=%d)"),
			PreviousDensity,
			Density,
			CurrentFogDensity,
			IsNight() ? TEXT("true") : TEXT("false"),
			static_cast<int32>(HeightFogComponent->Mobility));
	}
}

float UDayNightCycleSystem::GetSkyLightIntensity() const
{
	float Base = 0.0f;
	if (IsDay())
	{
		if (TimeOfDay < 0.05f)
		{
			Base = FMath::Lerp(0.1f, 0.5f, TimeOfDay / 0.05f);
		}
		else if (TimeOfDay < 0.45f)
		{
			Base = 1.0f;
		}
		else
		{
			Base = FMath::Lerp(1.0f, 0.1f, (TimeOfDay - 0.45f) / 0.05f);
		}
	}
	else
	{
		if (TimeOfDay < 0.55f)
		{
			Base = FMath::Lerp(0.1f, 0.02f, (TimeOfDay - 0.5f) / 0.05f);
		}
		else if (TimeOfDay < 0.95f)
		{
			Base = 0.02f;
		}
		else
		{
			Base = FMath::Lerp(0.02f, 0.1f, (TimeOfDay - 0.95f) / 0.05f);
		}
	}

	// Apply weather ambient light factor
	return FMath::Clamp(Base * CurrentAmbientLightFactor, 0.0f, 1.0f);
}

float UDayNightCycleSystem::GetSunPitchAngle() const
{
	return -TimeOfDay * 360.0f;
}

FString UDayNightCycleSystem::GetTimeString() const
{
	const float Hours24 = FMath::Fmod(TimeOfDay * 24.0f + 6.0f, 24.0f);
	const int32 Hour = FMath::FloorToInt(Hours24);
	const int32 Minute = FMath::FloorToInt(FMath::Fmod(Hours24, 1.0f) * 60.0f);
	return FString::Printf(TEXT("Day %d, %02d:%02d"), DayCount, Hour, Minute);
}

void UDayNightCycleSystem::SetTimeOfDay(float NewTime)
{
	TimeOfDay = FMath::Fmod(FMath::Max(0.0f, NewTime), 1.0f);
	bWasDay = IsDay();
	UpdateSunRotation();
	UpdateEffects();
}

// ==================== WEATHER ====================

FWeatherStateParams UDayNightCycleSystem::GetWeatherParams(EWeatherState State) const
{
	switch (State)
	{
	case EWeatherState::Clear:
		return MakeWeatherParams(0.0f, 120.0f, 1.0f, 0.0f, 0.5f, 0.0f, 0.0f, 1.0f, 1.0f, 120.0f, 240.0f);
	case EWeatherState::Overcast:
		return MakeWeatherParams(0.3f, 80.0f, 0.7f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 300.0f, 480.0f);
	case EWeatherState::Rain:
		return MakeWeatherParams(0.2f, 60.0f, 0.6f, 0.8f, 0.3f, 1.0f, 0.0f, 0.8f, 0.7f, 180.0f, 300.0f);
	case EWeatherState::Fog:
		{
			FWeatherStateParams P = MakeWeatherParams(FogDensityMax, 30.0f, 0.4f, 0.2f, 0.1f, 0.0f, 0.0f, MobAggressionFogMultiplier, 1.3f, 240.0f, 360.0f);
			return P;
		}
	case EWeatherState::AshStorm:
		return MakeWeatherParams(0.6f, 40.0f, 0.3f, 0.0f, 2.0f, 0.0f, 1.0f, 1.5f, 1.5f, 120.0f, 180.0f);
	default:
		return MakeWeatherParams(0.3f, 80.0f, 0.7f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 300.0f, 480.0f);
	}
}

void UDayNightCycleSystem::UpdateWeather(float DeltaTime)
{
	// Decrement weather timer
	WeatherTimeRemaining -= DeltaTime;
	if (WeatherTimeRemaining <= 0.0f && !bWeatherTransitioning)
	{
		SelectNewWeather();
	}

	// Advance transition
	if (bWeatherTransitioning)
	{
		TransitionElapsed += DeltaTime;
		WeatherTransitionAlpha = FMath::Clamp(TransitionElapsed / FMath::Max(TransitionDuration, 0.01f), 0.0f, 1.0f);
		ApplyWeatherTransition(WeatherTransitionAlpha);

		if (WeatherTransitionAlpha >= 1.0f)
		{
			const EWeatherState OldWeather = CurrentWeather;
			bWeatherTransitioning = false;
			CurrentWeather = TargetWeather;
			WeatherTransitionAlpha = 1.0f;
			OnWeatherChanged.Broadcast(static_cast<int32>(CurrentWeather), static_cast<int32>(OldWeather));

			// Reset timer for the new state
			FWeatherStateParams P = GetWeatherParams(CurrentWeather);
			WeatherTimeRemaining = FMath::FRandRange(
				FMath::Max(P.DurationMinSeconds, MinWeatherDurationSeconds),
				P.DurationMaxSeconds);
		}
	}

	UpdateEffects();
}

void UDayNightCycleSystem::SelectNewWeather()
{
	if (bWeatherTransitioning)
	{
		return;
	}

	const EWeatherState Previous = CurrentWeather;
	const EWeatherState Next = PickWeightedWeather();
	if (Next == Previous)
	{
		// Avoid same weather twice in a row: try again by forcing a different one
		// Simple fallback: advance to Overcast
		if (Next != EWeatherState::Overcast)
		{
			StartTransition(EWeatherState::Overcast);
			return;
		}
	}
	StartTransition(Next);
}

EWeatherState UDayNightCycleSystem::PickWeightedWeather() const
{
	// Build candidate list with weights
	struct FCandidate { EWeatherState State; float Weight; };
	TArray<FCandidate> Candidates;

	auto Add = [&](EWeatherState S, float W)
	{
		if (W > 0.0f)
		{
			Candidates.Add({ S, W });
		}
	};

	// Base weights (Clear/AshStorm driven by tuning knobs)
	Add(EWeatherState::Clear, ClearSkyProbability);
	Add(EWeatherState::Overcast, 0.40f);
	Add(EWeatherState::Rain, 0.20f);
	Add(EWeatherState::Fog, 0.20f);
	Add(EWeatherState::AshStorm, AshStormProbability);

	// Time of day modifiers (weights only: every weather can happen at any hour)
	for (FCandidate& C : Candidates)
	{
		if (IsDay())
		{
			if (C.State == EWeatherState::Clear) C.Weight *= 2.0f;
			if (C.State == EWeatherState::AshStorm) C.Weight *= 0.15f;
		}
		else
		{
			if (C.State == EWeatherState::Fog) C.Weight *= 1.5f;
			if (C.State == EWeatherState::AshStorm) C.Weight *= 3.0f;
		}
	}

	// Previous weather modifiers
	for (FCandidate& C : Candidates)
	{
		// No same weather twice in a row
		if (C.State == CurrentWeather)
		{
			C.Weight = 0.0f;
		}
		// Rain -> Fog x2
		if (CurrentWeather == EWeatherState::Rain && C.State == EWeatherState::Fog)
		{
			C.Weight *= 2.0f;
		}
		// Fog -> Clear x2
		if (CurrentWeather == EWeatherState::Fog && C.State == EWeatherState::Clear)
		{
			C.Weight *= 2.0f;
		}
	}

	// Remove zero-weight
	Candidates.RemoveAll([](const FCandidate& C) { return C.Weight <= 0.0f; });

	if (Candidates.Num() == 0)
	{
		return EWeatherState::Overcast;
	}

	// Normalize and pick
	float Total = 0.0f;
	for (const FCandidate& C : Candidates) Total += C.Weight;
	float Roll = FMath::FRandRange(0.0f, Total);
	float Acc = 0.0f;
	for (const FCandidate& C : Candidates)
	{
		Acc += C.Weight;
		if (Roll <= Acc)
		{
			return C.State;
		}
	}
	return Candidates.Last().State;
}

void UDayNightCycleSystem::StartTransition(EWeatherState ToState)
{
	if (ToState == CurrentWeather && !bWeatherTransitioning)
	{
		// No-op if same and not transitioning
		return;
	}

	TargetWeather = ToState;
	bWeatherTransitioning = true;
	TransitionElapsed = 0.0f;
	TransitionDuration = WeatherTransitionDuration;

	OnWeatherTransitionStarted.Broadcast(
		static_cast<int32>(CurrentWeather),
		static_cast<int32>(TargetWeather),
		TransitionDuration);

	UE_LOG(LogMinecraftDeWish, Log, TEXT("Weather: transitioning %d -> %d over %.1fs"),
		static_cast<int32>(CurrentWeather), static_cast<int32>(TargetWeather), TransitionDuration);
}

void UDayNightCycleSystem::ApplyWeatherTransition(float Alpha)
{
	FWeatherStateParams From = GetWeatherParams(CurrentWeather);
	FWeatherStateParams To = GetWeatherParams(TargetWeather);

	CurrentFogDensity = FMath::Lerp(From.FogDensity, To.FogDensity, Alpha);
	CurrentAmbientLightFactor = FMath::Lerp(From.AmbientLightFactor, To.AmbientLightFactor, Alpha);
	CurrentSurfaceWetness = FMath::Lerp(From.SurfaceWetness, To.SurfaceWetness, Alpha);
	CurrentMobSpawnRateMultiplier = FMath::Lerp(From.MobSpawnRate, To.MobSpawnRate, Alpha);
	CurrentMobAggressionMultiplier = FMath::Lerp(From.MobAggression, To.MobAggression, Alpha);

	OnFogDensityChanged.Broadcast(CurrentFogDensity);
}

void UDayNightCycleSystem::SetWeather(EWeatherState NewWeather, bool bImmediate)
{
	if (bImmediate)
	{
		const EWeatherState OldWeather = CurrentWeather;
		CurrentWeather = NewWeather;
		TargetWeather = NewWeather;
		bWeatherTransitioning = false;
		WeatherTransitionAlpha = 1.0f;
		FWeatherStateParams P = GetWeatherParams(NewWeather);
		CurrentFogDensity = P.FogDensity;
		CurrentAmbientLightFactor = P.AmbientLightFactor;
		CurrentSurfaceWetness = P.SurfaceWetness;
		CurrentMobSpawnRateMultiplier = P.MobSpawnRate;
		CurrentMobAggressionMultiplier = P.MobAggression;
		OnWeatherChanged.Broadcast(static_cast<int32>(CurrentWeather), static_cast<int32>(OldWeather));
		UpdateEffects();
	}
	else
	{
		StartTransition(NewWeather);
		UpdateEffects();
	}
}

float UDayNightCycleSystem::GetVisibilityBlocks() const
{
	FWeatherStateParams From = GetWeatherParams(CurrentWeather);
	FWeatherStateParams To = GetWeatherParams(TargetWeather);
	const float Alpha = bWeatherTransitioning ? WeatherTransitionAlpha : 1.0f;
	// When not transitioning, Alpha is 1.0 but From==To? Current==Target so lerp returns same.
	return FMath::Lerp(From.VisibilityBlocks, To.VisibilityBlocks, Alpha);
}

void UDayNightCycleSystem::CreateEffectComponents()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Fog post-process component
	if (!FogPostProcessComponent)
	{
		FogPostProcessComponent = NewObject<UPostProcessComponent>(Owner, TEXT("WeatherFogPostProcess"));
		if (FogPostProcessComponent)
		{
			Owner->AddInstanceComponent(FogPostProcessComponent);
			FogPostProcessComponent->RegisterComponent();
			FogPostProcessComponent->bUnbound = true;
		}
	}

	if (!RainField)
	{
		RainField = NewObject<UWeatherParticleFieldComponent>(Owner, TEXT("WeatherRainField"));
		if (RainField)
		{
			Owner->AddInstanceComponent(RainField);
			RainField->RegisterComponent();
			if (USceneComponent* RootComponent = Owner->GetRootComponent())
			{
				RainField->AttachToComponent(
					RootComponent,
					FAttachmentTransformRules::KeepWorldTransform);
			}
			RainField->InitializeField(
				/*Count=*/520,
				/*Radius=*/1600.0f,
				/*Height=*/1400.0f,
				/*MinSpeed=*/2200.0f,
				/*MaxSpeed=*/3200.0f,
				/*Width=*/2.0f,
				/*Length=*/90.0f,
				FLinearColor(0.22f, 0.30f, 0.45f, 0.45f),
				/*bAsh=*/false,
				/*Seed=*/0x51A7u);
		}
	}

	if (!AshField)
	{
		AshField = NewObject<UWeatherParticleFieldComponent>(Owner, TEXT("WeatherAshField"));
		if (AshField)
		{
			Owner->AddInstanceComponent(AshField);
			AshField->RegisterComponent();
			if (USceneComponent* RootComponent = Owner->GetRootComponent())
			{
				AshField->AttachToComponent(
					RootComponent,
					FAttachmentTransformRules::KeepWorldTransform);
			}
			AshField->InitializeField(
				/*Count=*/120,
				/*Radius=*/1200.0f,
				/*Height=*/1000.0f,
				/*MinSpeed=*/70.0f,
				/*MaxSpeed=*/140.0f,
				/*Width=*/2.0f,
				/*Length=*/3.0f,
				FLinearColor(0.30f, 0.18f, 0.08f, 0.25f),
				/*bAsh=*/true,
				/*Seed=*/0xA5A5u);
		}
	}
}

void UDayNightCycleSystem::DestroyEffectComponents()
{
	if (RainField) { RainField->DestroyComponent(); RainField = nullptr; }
	if (AshField) { AshField->DestroyComponent(); AshField = nullptr; }
	if (RainNiagaraComponent) { RainNiagaraComponent->DestroyComponent(); RainNiagaraComponent = nullptr; }
	if (AshNiagaraComponent) { AshNiagaraComponent->DestroyComponent(); AshNiagaraComponent = nullptr; }
	if (FogPostProcessComponent) { FogPostProcessComponent->DestroyComponent(); FogPostProcessComponent = nullptr; }
}

void UDayNightCycleSystem::UpdateEffects()
{
	FVector PlayerLocation = FVector::ZeroVector;
	bool bHasPlayer = false;
	bool bPlayerExposedToSky = true;
	if (AWorldGenerator* WG = Cast<AWorldGenerator>(GetOwner()))
	{
		if (UWorld* World = GetWorld())
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (APawn* Pawn = PC->GetPawn())
				{
					PlayerLocation = Pawn->GetActorLocation();
					bHasPlayer = true;
					const float BS = WG->BlockScale;
					const int32 VX = FMath::FloorToInt(PlayerLocation.X / BS);
					const int32 VY = FMath::FloorToInt(PlayerLocation.Y / BS);
					const int32 VZ = FMath::FloorToInt(PlayerLocation.Z / BS);
					for (int32 Z = VZ + 1; Z < WG->ChunkHeight; ++Z)
					{
						uint8 BlockID = 0;
						if (WG->GetVoxelAt(VX, VY, Z, BlockID) && BlockID != 0 && !FBlockHelpers::IsNonSolidBlock(BlockID))
						{
							bPlayerExposedToSky = false;
							break;
						}
					}
				}
			}
		}
	}
	if (CVarForceWeatherVisuals.GetValueOnGameThread() != 0)
	{
		bPlayerExposedToSky = true;
	}

	// Destination fog is the real ExponentialHeightFog component. With the Celestial Vault it
	// lives on the vault actor, and the day sequence keeps writing to it, so the weather is
	// re-applied from OnVaultSequenceUpdate after each sequence evaluation.
	ApplyFogToComponent();

	if (FogPostProcessComponent)
	{
		FogPostProcessComponent->BlendWeight = CurrentFogDensity;
		UMaterialInterface* FogMat = FogPostProcessMaterial.LoadSynchronous();
		if (FogMat && FogPostProcessComponent->Settings.WeightedBlendables.Array.Num() == 0)
		{
			FWeightedBlendable Blendable;
			Blendable.Weight = 1.0f;
			Blendable.Object = FogMat;
			FogPostProcessComponent->Settings.WeightedBlendables.Array.Add(Blendable);
		}
	}

	const float FromRain = (CurrentWeather == EWeatherState::Rain) ? 1.0f : 0.0f;
	const float ToRain = (TargetWeather == EWeatherState::Rain) ? 1.0f : 0.0f;
	const float RainFactor = bWeatherTransitioning
		? FMath::Lerp(FromRain, ToRain, WeatherTransitionAlpha)
		: FromRain;
	if (RainField)
	{
		if (bHasPlayer)
		{
			RainField->SetWorldLocation(PlayerLocation + FVector(0.0f, 0.0f, 100.0f));
		}
		RainField->SetFieldActive(RainFactor > 0.0f && bPlayerExposedToSky && bHasPlayer);
	}

	const float FromAsh = (CurrentWeather == EWeatherState::AshStorm) ? 1.0f : 0.0f;
	const float ToAsh = (TargetWeather == EWeatherState::AshStorm) ? 1.0f : 0.0f;
	const float AshFactor = bWeatherTransitioning
		? FMath::Lerp(FromAsh, ToAsh, WeatherTransitionAlpha)
		: FromAsh;
	if (AshField)
	{
		if (bHasPlayer)
		{
			AshField->SetWorldLocation(PlayerLocation + FVector(0.0f, 0.0f, 100.0f));
		}
		AshField->SetFieldActive(AshFactor > 0.0f && bPlayerExposedToSky && bHasPlayer);
	}
}

namespace
{
	UDayNightCycleSystem* FindDayNightSystem(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<AWorldGenerator> It(World); It; ++It)
		{
			if (UDayNightCycleSystem* System = It->FindComponentByClass<UDayNightCycleSystem>())
			{
				return System;
			}
		}
		return nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs GSetTimeCommand(
		TEXT("mdw.Env.SetTime"),
		TEXT("Set time of day [0..1], e.g. 0.25 noon, 0.75 midnight."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World)
			{
				UDayNightCycleSystem* System = FindDayNightSystem(World);
				if (!System || Args.IsEmpty())
				{
					return;
				}
				System->SetTimeOfDay(FCString::Atof(*Args[0]));
			}));

	FAutoConsoleCommandWithWorldAndArgs GSetWeatherCommand(
		TEXT("mdw.Env.SetWeather"),
		TEXT("Set weather [0=Clear,1=Overcast,2=Rain,3=Fog,4=Ash] and optional immediate flag."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World)
			{
				UDayNightCycleSystem* System = FindDayNightSystem(World);
				if (!System || Args.IsEmpty())
				{
					return;
				}
				const int32 WeatherIndex = FMath::Clamp(FCString::Atoi(*Args[0]), 0, 4);
				const bool bImmediate = Args.Num() > 1 ? FCString::Atoi(*Args[1]) != 0 : true;
				System->SetWeather(static_cast<EWeatherState>(WeatherIndex), bImmediate);
			}));
}

void UDayNightCycleSystem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UWorldSimulationSubsystem* Simulation = World->GetSubsystem<UWorldSimulationSubsystem>())
		{
			Simulation->UnregisterCadenceReceiver(ELegacySimulationProbe::DayNight, this);
		}
	}
	DestroyEffectComponents();
	Super::EndPlay(EndPlayReason);
}

void UDayNightCycleSystem::SaveWeatherState(float& OutTimeOfDay, int32& OutDayCount, int32& OutCurrentWeather,
	int32& OutTargetWeather, float& OutTransitionAlpha, float& OutTimeRemaining) const
{
	OutTimeOfDay = TimeOfDay;
	OutDayCount = DayCount;
	OutCurrentWeather = static_cast<int32>(CurrentWeather);
	OutTargetWeather = static_cast<int32>(TargetWeather);
	OutTransitionAlpha = WeatherTransitionAlpha;
	OutTimeRemaining = WeatherTimeRemaining;
}

void UDayNightCycleSystem::LoadWeatherState(float InTimeOfDay, int32 InDayCount, int32 InCurrentWeather,
	int32 InTargetWeather, float InTransitionAlpha, float InTimeRemaining)
{
	TimeOfDay = InTimeOfDay;
	DayCount = InDayCount;
	CurrentWeather = static_cast<EWeatherState>(InCurrentWeather);
	TargetWeather = static_cast<EWeatherState>(InTargetWeather);
	WeatherTransitionAlpha = InTransitionAlpha;
	WeatherTimeRemaining = InTimeRemaining;
	bWeatherTransitioning = (CurrentWeather != TargetWeather);
	bWasDay = IsDay();
	UpdateSunRotation();
	// Restore interpolated values
	FWeatherStateParams From = GetWeatherParams(CurrentWeather);
	FWeatherStateParams To = GetWeatherParams(TargetWeather);
	CurrentFogDensity = FMath::Lerp(From.FogDensity, To.FogDensity, WeatherTransitionAlpha);
	CurrentAmbientLightFactor = FMath::Lerp(From.AmbientLightFactor, To.AmbientLightFactor, WeatherTransitionAlpha);
	CurrentSurfaceWetness = FMath::Lerp(From.SurfaceWetness, To.SurfaceWetness, WeatherTransitionAlpha);
	CurrentMobSpawnRateMultiplier = FMath::Lerp(From.MobSpawnRate, To.MobSpawnRate, WeatherTransitionAlpha);
	CurrentMobAggressionMultiplier = FMath::Lerp(From.MobAggression, To.MobAggression, WeatherTransitionAlpha);
	UpdateEffects();
}
