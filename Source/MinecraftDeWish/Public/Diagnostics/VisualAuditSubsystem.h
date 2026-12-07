#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "VisualAuditSubsystem.generated.h"

class AWorldGenerator;

/**
 * Development-only visual verification harness.
 *
 * Triggered by `-VisualAudit` or `mdw.VisualAudit`. It forces time/weather presets, spawns the
 * four visible mob Blueprints in front of the player, captures PNGs into Saved/Screenshots/VisualAudit,
 * and exits. It has no effect unless explicitly started.
 */
UCLASS()
class MINECRAFTDEWISH_API UVisualAuditSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

	UFUNCTION(BlueprintCallable, Category = "Diagnostics")
	void StartAudit(float StepDelaySeconds = 5.0f);

	/** Captures the same night sky at several hours with a locked camera, to prove the
	 *  celestial vault rotates the stars over time. Triggered by `-NightRotate`. */
	UFUNCTION(BlueprintCallable, Category = "Diagnostics")
	void StartNightRotationAudit(float StepDelaySeconds = 5.0f);

	/** Captures ten consecutive frames at a fixed time to detect lighting flicker. */
	UFUNCTION(BlueprintCallable, Category = "Diagnostics")
	void StartFlickerCheck();

private:
	void FlickerStep();
	void AdvanceStep();
	void ApplyPreset(int32 PresetIndex);
	void AdvanceToNextPreset();
	void NightRotationStep();
	void ApplyTime(float TimeOfDay);
	void ApplyWeather(int32 WeatherIndex);
	void SpawnShowcaseMobs();
	void Capture(const FString& Name);
	void Finish();

	FTimerHandle StepTimer;
	TWeakObjectPtr<UWorld> AuditWorld;
	TWeakObjectPtr<AWorldGenerator> Generator;
	float StepDelay = 2.0f;
	int32 StepIndex = 0;
	int32 NightStepIndex = 0;
	int32 FlickerIndex = 0;
	bool bDawnRotationMode = false;
	bool bAwaitingCapture = false;
	bool bRunning = false;
};
