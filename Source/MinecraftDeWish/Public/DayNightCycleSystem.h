#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Simulation/SimulationCadenceReceiver.h"
#include "DayNightCycleSystem.generated.h"

class UNiagaraComponent;
class UPostProcessComponent;
class UMaterialInterface;
class UNiagaraSystem;
class ASkyLight;
class AExponentialHeightFog;
class ASkyAtmosphere;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UWeatherParticleFieldComponent;
class AStaticMeshActor;
class UMaterialInterface;
class USkyAtmosphereComponent;
class ACelestialVaultDaySequenceActor;

/** Delegate for time-of-day changes (fired every in-game minute) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTimeChanged, float, TimeOfDay, bool, bIsDay);

/** Delegate fired when the weather state changes (after transition completes) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeatherChanged, int32, NewWeather, int32, OldWeather);

/** Delegate fired when a weather transition starts */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnWeatherTransitionStarted, int32, FromWeather, int32, ToWeather, float, Duration);

/** Delegate fired when fog density changes (for UI / post-process weight) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFogDensityChanged, float, FogDensity);

/**
 * EWeatherState
 *
 * The five atmospheric states supported by the weather system.
 */
UENUM(BlueprintType)
enum class EWeatherState : uint8
{
	Clear      = 0,
	Overcast   = 1,
	Rain       = 2,
	Fog        = 3,
	AshStorm   = 4
};

/**
 * FWeatherStateParams
 *
 * Per-state target values used to lerp fog, light, particles and mob modifiers
 * during a transition.
 */
USTRUCT(BlueprintType)
struct FWeatherStateParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float FogDensity = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float VisibilityBlocks = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float AmbientLightFactor = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float SurfaceWetness = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float ParticleSpawnDust = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float RainParticleRate = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float AshParticleRate = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float MobAggression = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float MobSpawnRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float DurationMinSeconds = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float DurationMaxSeconds = 240.0f;

	/** Additive bias on the cloud material's global coverage (-0.2 is the plugin default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float CloudCoverageBias = 0.0f;

	/** Multiplier on the cloud material's global density (default 0.008). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float CloudDensityScale = 1.0f;

	/** Tint applied to the cloud albedo (grey-blue for rain, brown for ash). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	FLinearColor CloudAlbedoTint = FLinearColor::White;

	/** Multiplier for the deep sky, the stars and the sky brightness (1 = clear night). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float SkyDim = 1.0f;
};

/**
 * UDayNightCycleSystem
 *
 * Manages a 20-minute day/night cycle and the dynamic weather state machine.
 * Weather states transition smoothly (30-60s lerp) and affect fog density,
 * ambient light, surface wetness, particle spawn rates and mob behaviour.
 */
UCLASS(BlueprintType, Blueprintable, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MINECRAFTDEWISH_API UDayNightCycleSystem : public UActorComponent, public ISimulationCadenceReceiver
{
	GENERATED_BODY()

public:
	UDayNightCycleSystem();

	/** Scheduler-owned cadence entry point (Game Thread). */
	virtual void HandleSimulationCadence(ELegacySimulationProbe Probe, double StepSeconds) override;

	// ==================== DAY/NIGHT SETTINGS ====================

	/** Full cycle duration in seconds (default 1200 = 20 minutes) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Settings", meta = (ClampMin = "600", ClampMax = "2400"))
	float CycleDurationSeconds = 1200.0f;

	/**
	 * Time of day [0.0 - 1.0] at which a new world starts. Applied in BeginPlay, after the
	 * level and Blueprint defaults, so the game always opens in daylight. Loading a save
	 * overrides it through LoadWeatherState().
	 *
	 * 0.25 = 12:00. The previous 0.05 start (07:12) is before sunrise at the Celestial
	 * Vault's configured location and date (Paris, January 1), so the sky opened at night.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float InitialTimeOfDay = 0.25f;

	/** Current time of day [0.0 - 1.0] */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DayNight|State")
	float TimeOfDay = 0.25f;

	/** Whether to pause the cycle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Settings")
	bool bPauseCycle = false;

	/** Reference to the directional light (sun) to rotate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Settings")
	AActor* SunLightActor = nullptr;

	/**
	 * Fixed exposure (EV100) used at noon; the vault lights the level in physical units.
	 * Capped at 12 so the Lumen cached-lighting pre-exposure range [-8, 12] is not clipped.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Exposure", meta = (ClampMin = "8.0", ClampMax = "12.0"))
	float DayExposureEV100 = 12.0f;

	/** Fixed exposure (EV100) used at night; lower values keep the night dark and moody. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Exposure", meta = (ClampMin = "2.0", ClampMax = "14.0"))
	float NightExposureEV100 = 7.0f;

	/** Maximum drift (in game hours) between the simulation clock and the vault before it is
	 *  re-synced. The vault plays continuously for smooth interpolation; warps are rare. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Exposure", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float VaultResyncThresholdHours = 0.05f;

	/** Stylised moon light intensity in lux while the sun is below the horizon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Exposure", meta = (ClampMin = "0.0", ClampMax = "2000.0"))
	float NightMoonLightIntensity = 40.0f;

	/** Amplitude of the slow fog density drift (0 = fixed per weather, 0.8 = very variable). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Fog", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float FogVariation = 0.35f;

	/** Drift speed of the cloud material time parameter. 1 = one second of cloud animation per
	 *  real second; the day cycle runs 72x faster, so the sequence time must not drive it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayNight|Clouds", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float CloudDriftSpeed = 1.0f;

	// ==================== WEATHER SETTINGS (TUNING KNOBS) ====================

	/** Weather change lerp time in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Settings", meta = (ClampMin = "15", ClampMax = "120"))
	float WeatherTransitionDuration = 45.0f;

	/** Maximum fog density (used to scale the Fog state) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Settings", meta = (ClampMin = "0.3", ClampMax = "1.0"))
	float FogDensityMax = 0.8f;

	/** Chance of an ash storm at night (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Settings", meta = (ClampMin = "0.0", ClampMax = "0.2"))
	float AshStormProbability = 0.05f;

	/** Chance of a clear sky (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Settings", meta = (ClampMin = "0.0", ClampMax = "0.3"))
	float ClearSkyProbability = 0.10f;

	/** Rain particle spawn rate (particles/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Settings", meta = (ClampMin = "100", ClampMax = "2000"))
	int32 RainParticleRate = 500;

	/** Ash particle spawn rate (particles/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Settings", meta = (ClampMin = "50", ClampMax = "1000"))
	int32 AshParticleRate = 300;

	/** Mob aggression multiplier in fog */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Settings", meta = (ClampMin = "1.0", ClampMax = "2.0"))
	float MobAggressionFogMultiplier = 1.2f;

	/** Minimum seconds before weather can change again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Settings", meta = (ClampMin = "0", ClampMax = "300"))
	float MinWeatherDurationSeconds = 0.0f;

	// ==================== WEATHER STATE (RUNTIME) ====================

	/** Current (settled) weather state */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	EWeatherState CurrentWeather = EWeatherState::Overcast;

	/** Weather state we are transitioning towards */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	EWeatherState TargetWeather = EWeatherState::Overcast;

	/** True while a transition is in progress */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	bool bWeatherTransitioning = false;

	/** Transition progress [0.0 - 1.0] */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float WeatherTransitionAlpha = 1.0f;

	/** Seconds remaining before the next weather change is allowed */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float WeatherTimeRemaining = 300.0f;

	// ==================== INTERPOLATED VALUES (RUNTIME) ====================

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float CurrentFogDensity = 0.3f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float CurrentAmbientLightFactor = 0.7f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float CurrentSurfaceWetness = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float CurrentMobSpawnRateMultiplier = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float CurrentMobAggressionMultiplier = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float CurrentSkyDim = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float CurrentCloudCoverageBias = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	float CurrentCloudDensityScale = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|State")
	FLinearColor CurrentCloudAlbedoTint = FLinearColor::White;

	// ==================== CONTENT REFERENCES ====================

	/** Fog post-process material (M_PP_Fog). Assign in editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Content")
	TSoftObjectPtr<UMaterialInterface> FogPostProcessMaterial;

	/** Rain Niagara system (NS_Rain). Assign in editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Content")
	TSoftObjectPtr<UNiagaraSystem> RainNiagaraSystem;

	/** Ash storm Niagara system (NS_AshStorm). Assign in editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Content")
	TSoftObjectPtr<UNiagaraSystem> AshNiagaraSystem;

	// ==================== EVENTS ====================

	UPROPERTY(BlueprintAssignable, Category = "DayNight|Events")
	FOnTimeChanged OnTimeChanged;

	UPROPERTY(BlueprintAssignable, Category = "Weather|Events")
	FOnWeatherChanged OnWeatherChanged;

	UPROPERTY(BlueprintAssignable, Category = "Weather|Events")
	FOnWeatherTransitionStarted OnWeatherTransitionStarted;

	UPROPERTY(BlueprintAssignable, Category = "Weather|Events")
	FOnFogDensityChanged OnFogDensityChanged;

	// ==================== QUERIES ====================

	/** Returns true during daytime [0.0, 0.5) */
	UFUNCTION(BlueprintPure, Category = "DayNight")
	bool IsDay() const { return TimeOfDay >= 0.0f && TimeOfDay < 0.5f; }

	/** Returns true during nighttime [0.5, 1.0) */
	UFUNCTION(BlueprintPure, Category = "DayNight")
	bool IsNight() const { return !IsDay(); }

	/** Returns sky light intensity [0.0 - 1.0] for light level calculations */
	UFUNCTION(BlueprintPure, Category = "DayNight")
	float GetSkyLightIntensity() const;

	/** Returns sun pitch angle in degrees for directional light rotation */
	UFUNCTION(BlueprintPure, Category = "DayNight")
	float GetSunPitchAngle() const;

	/** Returns a human-readable time string (e.g., "Day 1, 12:00") */
	UFUNCTION(BlueprintPure, Category = "DayNight")
	FString GetTimeString() const;

	/** Returns the current day count (starting from 1) */
	UFUNCTION(BlueprintPure, Category = "DayNight")
	int32 GetDayCount() const { return DayCount; }

	/** Manually set time of day [0.0 - 1.0] */
	UFUNCTION(BlueprintCallable, Category = "DayNight")
	void SetTimeOfDay(float NewTime);

	/** Returns the current weather state as int32 (for Blueprint) */
	UFUNCTION(BlueprintPure, Category = "Weather")
	int32 GetWeatherState() const { return static_cast<int32>(CurrentWeather); }

	/** Returns the target weather state as int32 */
	UFUNCTION(BlueprintPure, Category = "Weather")
	int32 GetTargetWeatherState() const { return static_cast<int32>(TargetWeather); }

	/** Returns fog density [0.0 - 1.0] */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetFogDensity() const { return CurrentFogDensity; }

	/** Returns ambient light factor (weather) [0.0 - 1.0] */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetAmbientLightFactor() const { return CurrentAmbientLightFactor; }

	/** Returns surface wetness [0.0 - 1.0] */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetSurfaceWetness() const { return CurrentSurfaceWetness; }

	/** Returns mob spawn rate multiplier for the current weather */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetMobSpawnRateMultiplier() const { return CurrentMobSpawnRateMultiplier; }

	/** Returns mob aggression multiplier for the current weather */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetMobAggressionMultiplier() const { return CurrentMobAggressionMultiplier; }

	/** Returns visibility in blocks for the current weather */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetVisibilityBlocks() const;

	/** Manually force a weather state (starts a transition) */
	UFUNCTION(BlueprintCallable, Category = "Weather")
	void SetWeather(EWeatherState NewWeather, bool bImmediate = false);

	/** Returns params for a given weather state */
	UFUNCTION(BlueprintPure, Category = "Weather")
	FWeatherStateParams GetWeatherParams(EWeatherState State) const;

	/** Save/restore helpers */
	UFUNCTION(BlueprintCallable, Category = "Weather|Save")
	void SaveWeatherState(float& OutTimeOfDay, int32& OutDayCount, int32& OutCurrentWeather,
		int32& OutTargetWeather, float& OutTransitionAlpha, float& OutTimeRemaining) const;

	UFUNCTION(BlueprintCallable, Category = "Weather|Save")
	void LoadWeatherState(float InTimeOfDay, int32 InDayCount, int32 InCurrentWeather,
		int32 InTargetWeather, float InTransitionAlpha, float InTimeRemaining);

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	int32 DayCount = 1;
	bool bWasDay = true;

	void AdvanceSimulation(float DeltaTime);
	void ResolveEnvironmentActors();
	FLinearColor GetSunColor() const;
	void UpdateSunRotation();
	void UpdateVaultEnvironment();
	void ApplyVaultLighting();
	void ApplyFogToComponent();
	void OnVaultSequenceUpdate();
	void ApplyExposure(float EV100);
	float GetHours24() const;
	void UpdateWeather(float DeltaTime);
	void SelectNewWeather();
	float ComputeWeatherWeight(EWeatherState State) const;
	void ApplyWeatherTransition(float Alpha);
	void StartTransition(EWeatherState ToState);
	void UpdateEffects();
	void CreateEffectComponents();
	void DestroyEffectComponents();

	EWeatherState PickWeightedWeather() const;

	UPROPERTY()
	TObjectPtr<ASkyLight> SkyLightActor = nullptr;

	UPROPERTY()
	TObjectPtr<AExponentialHeightFog> HeightFogActor = nullptr;

	UPROPERTY()
	TObjectPtr<ASkyAtmosphere> SkyAtmosphereActor = nullptr;

	UPROPERTY()
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphereComponent = nullptr;

	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyLightComponent = nullptr;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> HeightFogComponent = nullptr;

	UPROPERTY()
	TObjectPtr<UPostProcessComponent> FogPostProcessComponent = nullptr;

	/** Optional Epic Celestial Vault day sequence actor; when present it owns the sun,
	 *  moon, atmosphere, sky light and volumetric clouds, and our clock drives its time. */
	UPROPERTY()
	TObjectPtr<ACelestialVaultDaySequenceActor> VaultActor = nullptr;

	/** Last time (hours) pushed to the vault, to avoid warping its sequence every tick. */
	float LastVaultHours = -1.0f;

	/** Last EV100 written to the post-process volumes, to avoid redundant writes per frame. */
	float LastAppliedEV100 = -1000.0f;

	/** Dynamic instance of the cloud material, driven at real-time drift speed. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CloudMaterialInstance = nullptr;

	/** Dynamic instances of the star and deep-sky materials, dimmed by weather. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> StarMaterialInstance = nullptr;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DeepSkyMaterialInstance = nullptr;

	UPROPERTY()
	TObjectPtr<UWeatherParticleFieldComponent> RainField = nullptr;

	UPROPERTY()
	TObjectPtr<UWeatherParticleFieldComponent> AshField = nullptr;

	/** Continuous simulation time, used to drift the fog without wall clocks. */
	float ElapsedSeconds = 0.0f;

	/** Last time the sky smoothness diagnostic was logged. */
	float LastSkyLogSeconds = -10.0f;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> RainNiagaraComponent = nullptr;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> AshNiagaraComponent = nullptr;

	float TransitionElapsed = 0.0f;
	float TransitionDuration = 45.0f;
};