#pragma once

#include "CoreMinimal.h"
#include "Simulation/DeterministicScheduler.h"
#include "Simulation/FixedStepClock.h"
#include "Subsystems/WorldSubsystem.h"
#include "WorldSimulationSubsystem.generated.h"

class UWorldSimulationSettings;

/**
 * Game Thread authority for the fixed simulation clock and deterministic scheduler.
 *
 * The first package runs only synthetic cadence probes. Existing gameplay ticks and timers remain
 * authoritative until later equivalence packages are approved.
 */
UCLASS()
class MINECRAFTDEWISH_API UWorldSimulationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
	virtual TStatId GetStatId() const override;
	virtual void Tick(float DeltaTime) override;

	/**
	 * Record one execution of an existing gameplay tick/timer.
	 *
	 * Counts are observed per path, not per mob. Exact per-instance equivalence is established
	 * only when that path is migrated and its tests compare scheduler output with legacy output.
	 */
	void RecordLegacyExecution(ELegacySimulationProbe Probe);

	/** Copy current scheduler and cadence counters. */
	FSimulationTelemetrySnapshot GetTelemetry() const;

	/** Current authoritative fixed-step tick. */
	FSimulationTick GetCurrentTick() const { return CurrentTick; }

	/**
	 * Register a Game Thread receiver for a migrated cadence path.
	 *
	 * Duplicate registrations of the same object are ignored. The subsystem holds only a weak
	 * reference and removes stale entries during dispatch.
	 */
	void RegisterCadenceReceiver(ELegacySimulationProbe Probe, UObject* Receiver);

	/** Remove a previously registered receiver. Safe to call more than once. */
	void UnregisterCadenceReceiver(ELegacySimulationProbe Probe, UObject* Receiver);

	/**
	 * True when the component's legacy Tick/Timer body must still run.
	 *
	 * Returns true when migration is disabled, the scheduler is disabled, or no live receiver
	 * exists for the path, preserving a safe rollback.
	 */
	bool ShouldRunLegacyCadence(ELegacySimulationProbe Probe) const;

	/** True when the path is currently configured to run from the scheduler. */
	bool IsCadenceMigrated(ELegacySimulationProbe Probe) const;

	/**
	 * Start a per-frame telemetry CSV capture.
	 *
	 * @param Label Short file tag, sanitized to letters, digits, dash, and underscore.
	 * @param DurationSeconds Auto-stop delay; clamped to at least one second.
	 * @param bQuitWhenFinished Request application exit after the CSV is written.
	 * @return True when a new capture started.
	 */
	UFUNCTION(BlueprintCallable, Category = "Simulation|Reference")
	bool StartReferenceCapture(
		const FString& Label = TEXT("reference"),
		float DurationSeconds = 120.0f,
		bool bQuitWhenFinished = false);

	/** Stop the active capture, write the CSV, and log its summary. */
	UFUNCTION(BlueprintCallable, Category = "Simulation|Reference")
	bool StopReferenceCapture();

	UFUNCTION(BlueprintPure, Category = "Simulation|Reference")
	bool IsReferenceCaptureActive() const { return bReferenceCaptureActive; }

	/** Absolute path written by the last completed capture. */
	UFUNCTION(BlueprintPure, Category = "Simulation|Reference")
	FString GetLastReferenceOutputPath() const { return LastReferenceOutputPath; }

private:
	void RunFixedStep();
	void ScheduleInitialShadowWork();
	void ScheduleNextShadowWork(ELegacySimulationProbe Probe);
	int32 GetProbePeriodTicks(ELegacySimulationProbe Probe) const;
	void CaptureReferenceSample(float DeltaSeconds);
	void FinishReferenceCapture();
	void DispatchCadence(ELegacySimulationProbe Probe);
	bool HasCadenceReceiver(ELegacySimulationProbe Probe) const;
	static FString MakeReferenceOutputPath(const FString& Label);

	const UWorldSimulationSettings* Settings = nullptr;
	FFixedStepClock Clock;
	FDeterministicSimulationScheduler Scheduler;
	FSimulationTick CurrentTick = 0;
	uint64 ExecutedWork = 0;
	double DroppedTimeSeconds = 0.0;
	TStaticArray<uint64, static_cast<uint32>(ELegacySimulationProbe::Count)> ExpectedExecutions{};
	TStaticArray<uint64, static_cast<uint32>(ELegacySimulationProbe::Count)> ObservedExecutions{};
	TStaticArray<uint64, static_cast<uint32>(ELegacySimulationProbe::Count)> DispatchedCadence{};
	TStaticArray<FSimulationTick, static_cast<uint32>(ELegacySimulationProbe::Count)> LastObservedTicks{};
	TStaticArray<FSimulationTick, static_cast<uint32>(ELegacySimulationProbe::Count)> MaximumObservedGapTicks{};
	TArray<TArray<TWeakObjectPtr<UObject>>> CadenceReceivers;

	bool bReferenceCaptureActive = false;
	bool bQuitAfterReferenceCapture = false;
	double ReferenceCaptureStartSeconds = 0.0;
	double ReferenceCaptureDurationSeconds = 120.0;
	FString LastReferenceOutputPath;
	TArray<FString> ReferenceRows;
	TArray<float> ReferenceFrameTimesMs;
	FSimulationTelemetrySnapshot ReferenceStartTelemetry;
};
