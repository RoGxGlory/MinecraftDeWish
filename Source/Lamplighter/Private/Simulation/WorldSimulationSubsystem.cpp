#include "Simulation/WorldSimulationSubsystem.h"

#include "Simulation/SimulationCadenceReceiver.h"
#include "Simulation/WorldSimulationSettings.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Stats/Stats.h"

DEFINE_LOG_CATEGORY_STATIC(LogWorldSimulation, Log, All);

namespace
{
	constexpr uint64 ShadowPartitionId = 1;

	TAutoConsoleVariable<int32> CVarMigrateDayNight(
		TEXT("mdw.Sim.MigrateDayNight"),
		0,
		TEXT("Run day/night cadence from the deterministic scheduler (0 = legacy timer, 1 = scheduler)."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarMigrateVitals(
		TEXT("mdw.Sim.MigrateVitals"),
		0,
		TEXT("Run player vitals cadence from the deterministic scheduler (0 = legacy tick, 1 = scheduler)."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarMigrateAll(
		TEXT("mdw.Sim.MigrateAll"),
		0,
		TEXT("Migrate every approved cadence path for a reference run (per-path CVars remain the rollback controls)."),
		ECVF_Default);

	int32 ToProbeIndex(const ELegacySimulationProbe Probe)
	{
		return static_cast<int32>(Probe);
	}

	const TCHAR* ToProbeName(const ELegacySimulationProbe Probe)
	{
		switch (Probe)
		{
		case ELegacySimulationProbe::WorldStreaming:
			return TEXT("WorldStreaming");
		case ELegacySimulationProbe::DayNight:
			return TEXT("DayNight");
		case ELegacySimulationProbe::PlayerVitals:
			return TEXT("PlayerVitals");
		case ELegacySimulationProbe::MobSpawner:
			return TEXT("MobSpawner");
		case ELegacySimulationProbe::MobUpdate:
			return TEXT("MobUpdate");
		case ELegacySimulationProbe::MobSunlight:
			return TEXT("MobSunlight");
		default:
			return TEXT("Unknown");
		}
	}

	FVector GetReferencePlayerLocation(const UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		return Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	}

	void DumpSimulationTelemetry(UWorld* World)
	{
		UWorldSimulationSubsystem* Simulation = World ? World->GetSubsystem<UWorldSimulationSubsystem>() : nullptr;
		if (!Simulation)
		{
			UE_LOG(LogWorldSimulation, Warning, TEXT("World simulation subsystem is unavailable in this world."));
			return;
		}

		const FSimulationTelemetrySnapshot Telemetry = Simulation->GetTelemetry();
		UE_LOG(LogWorldSimulation, Display,
			TEXT("tick=%llu pending=%d executed=%llu coalesced=%llu deferred=%llu dropped=%.3fs"),
			Telemetry.CurrentTick,
			Telemetry.PendingWork,
			Telemetry.ExecutedWork,
			Telemetry.CoalescedWork,
			Telemetry.DeferredWork,
			Telemetry.DroppedTimeSeconds);

		for (int32 Index = 0; Index < static_cast<int32>(ELegacySimulationProbe::Count); ++Index)
		{
			const ELegacySimulationProbe Probe = static_cast<ELegacySimulationProbe>(Index);
			UE_LOG(LogWorldSimulation, Display,
				TEXT("%s: expected=%llu observed=%llu dispatched=%llu max_gap_ticks=%llu mode=%s"),
				ToProbeName(Probe),
				Telemetry.ExpectedExecutions[Index],
				Telemetry.ObservedExecutions[Index],
				Telemetry.DispatchedCadence[Index],
				Telemetry.MaximumObservedGapTicks[Index],
				Simulation->IsCadenceMigrated(Probe) ? TEXT("scheduler") : TEXT("legacy"));
		}
	}

	FAutoConsoleCommandWithWorld GSimulationTelemetryCommand(
		TEXT("mdw.Sim.DumpTelemetry"),
		TEXT("Log deterministic scheduler and legacy-cadence counters for the current world."),
		FConsoleCommandWithWorldDelegate::CreateStatic(DumpSimulationTelemetry));

	FAutoConsoleCommandWithWorldAndArgs GReferenceStartCommand(
		TEXT("mdw.Sim.Reference.Start"),
		TEXT("Start a telemetry CSV capture: [label] [durationSeconds] [quitWhenDone]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World)
			{
				UWorldSimulationSubsystem* Simulation =
					World ? World->GetSubsystem<UWorldSimulationSubsystem>() : nullptr;
				if (!Simulation)
				{
					UE_LOG(LogWorldSimulation, Warning, TEXT("World simulation subsystem is unavailable in this world."));
					return;
				}

				const FString Label = Args.Num() > 0 ? Args[0] : FString(TEXT("reference"));
				const float DurationSeconds = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 120.0f;
				const bool bQuitWhenDone = Args.Num() > 2 && FCString::Atoi(*Args[2]) != 0;
				Simulation->StartReferenceCapture(Label, DurationSeconds, bQuitWhenDone);
			}));

	FAutoConsoleCommandWithWorld GReferenceStopCommand(
		TEXT("mdw.Sim.Reference.Stop"),
		TEXT("Stop the active simulation telemetry capture and write its CSV."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld* World)
			{
				UWorldSimulationSubsystem* Simulation =
					World ? World->GetSubsystem<UWorldSimulationSubsystem>() : nullptr;
				if (!Simulation)
				{
					UE_LOG(LogWorldSimulation, Warning, TEXT("World simulation subsystem is unavailable in this world."));
					return;
				}
				Simulation->StopReferenceCapture();
			}));
}

void UWorldSimulationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Settings = GetDefault<UWorldSimulationSettings>();
	check(Settings);
	CadenceReceivers.SetNum(static_cast<int32>(ELegacySimulationProbe::Count));

	FFixedStepClockConfig Config;
	Config.FixedStepSeconds = 1.0 / FMath::Max(Settings->FixedStepHz, 1.0);
	Config.MaxStepsPerFrame = Settings->MaxCatchUpStepsPerFrame;
	Config.MaxAccumulatedSeconds = Settings->MaxAccumulatedSeconds;
	Clock.Configure(Config);
}

void UWorldSimulationSubsystem::Deinitialize()
{
	Scheduler.Reset();
	CadenceReceivers.Reset();
	Settings = nullptr;
	Super::Deinitialize();
}

void UWorldSimulationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	ScheduleInitialShadowWork();

	FString ReferenceSpec;
	if (FParse::Value(FCommandLine::Get(), TEXT("SimReference="), ReferenceSpec))
	{
		FString Label = ReferenceSpec;
		FString DurationText;
		double DurationSeconds = 120.0;
		if (ReferenceSpec.Split(TEXT(":"), &Label, &DurationText))
		{
			DurationSeconds = FCString::Atod(*DurationText);
		}

		const bool bQuitWhenDone = FParse::Param(FCommandLine::Get(), TEXT("SimReferenceQuit"));
		StartReferenceCapture(Label, static_cast<float>(DurationSeconds), bQuitWhenDone);
	}
}

bool UWorldSimulationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UWorldSimulationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWorldSimulationSubsystem, STATGROUP_Tickables);
}

void UWorldSimulationSubsystem::Tick(const float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UWorldSimulationSubsystem::Tick);
	Super::Tick(DeltaTime);

	const FFixedStepAdvanceResult AdvanceResult = Clock.Advance(DeltaTime);
	DroppedTimeSeconds += AdvanceResult.DroppedSeconds;
	for (int32 StepIndex = 0; StepIndex < AdvanceResult.StepsToRun; ++StepIndex)
	{
		RunFixedStep();
	}

	if (bReferenceCaptureActive)
	{
		CaptureReferenceSample(DeltaTime);
		if (FPlatformTime::Seconds() - ReferenceCaptureStartSeconds >= ReferenceCaptureDurationSeconds)
		{
			FinishReferenceCapture();
		}
	}
}

void UWorldSimulationSubsystem::RecordLegacyExecution(const ELegacySimulationProbe Probe)
{
	const int32 ProbeIndex = ToProbeIndex(Probe);
	if (ProbeIndex < 0 || ProbeIndex >= static_cast<int32>(ObservedExecutions.Num()))
	{
		return;
	}

	++ObservedExecutions[ProbeIndex];
	if (LastObservedTicks[ProbeIndex] > 0)
	{
		MaximumObservedGapTicks[ProbeIndex] = FMath::Max(
			MaximumObservedGapTicks[ProbeIndex],
			CurrentTick - LastObservedTicks[ProbeIndex]);
	}
	LastObservedTicks[ProbeIndex] = CurrentTick;
}

FSimulationTelemetrySnapshot UWorldSimulationSubsystem::GetTelemetry() const
{
	FSimulationTelemetrySnapshot Snapshot;
	Snapshot.CurrentTick = CurrentTick;
	Snapshot.PendingWork = Scheduler.Num();
	Snapshot.ExecutedWork = ExecutedWork;
	Snapshot.CoalescedWork = Scheduler.GetCoalescedCount();
	Snapshot.DeferredWork = Scheduler.GetDeferredCount();
	Snapshot.DroppedTimeSeconds = DroppedTimeSeconds;
	Snapshot.ExpectedExecutions = ExpectedExecutions;
	Snapshot.ObservedExecutions = ObservedExecutions;
	Snapshot.DispatchedCadence = DispatchedCadence;
	Snapshot.MaximumObservedGapTicks = MaximumObservedGapTicks;
	return Snapshot;
}

void UWorldSimulationSubsystem::RegisterCadenceReceiver(
	const ELegacySimulationProbe Probe,
	UObject* Receiver)
{
	const int32 ProbeIndex = ToProbeIndex(Probe);
	if (!Receiver || !CadenceReceivers.IsValidIndex(ProbeIndex))
	{
		return;
	}

	TArray<TWeakObjectPtr<UObject>>& Receivers = CadenceReceivers[ProbeIndex];
	for (const TWeakObjectPtr<UObject>& Existing : Receivers)
	{
		if (Existing.Get() == Receiver)
		{
			return;
		}
	}
	Receivers.Add(Receiver);

	UE_LOG(LogWorldSimulation, Display,
		TEXT("Cadence receiver registered: %s -> %s"),
		ToProbeName(Probe),
		*Receiver->GetName());
}

void UWorldSimulationSubsystem::UnregisterCadenceReceiver(
	const ELegacySimulationProbe Probe,
	UObject* Receiver)
{
	const int32 ProbeIndex = ToProbeIndex(Probe);
	if (!CadenceReceivers.IsValidIndex(ProbeIndex))
	{
		return;
	}

	TArray<TWeakObjectPtr<UObject>>& Receivers = CadenceReceivers[ProbeIndex];
	for (int32 Index = Receivers.Num() - 1; Index >= 0; --Index)
	{
		if (!Receivers[Index].IsValid() || Receivers[Index].Get() == Receiver)
		{
			Receivers.RemoveAtSwap(Index);
		}
	}
}

bool UWorldSimulationSubsystem::ShouldRunLegacyCadence(const ELegacySimulationProbe Probe) const
{
	const bool bSchedulerEnabled = Settings && Settings->bEnableShadowScheduler;
	return SimulationCadencePolicy::ShouldRunLegacy(
		bSchedulerEnabled,
		IsCadenceMigrated(Probe),
		HasCadenceReceiver(Probe));
}

bool UWorldSimulationSubsystem::IsCadenceMigrated(const ELegacySimulationProbe Probe) const
{
	if (CVarMigrateAll.GetValueOnGameThread() != 0
		&& (Probe == ELegacySimulationProbe::DayNight || Probe == ELegacySimulationProbe::PlayerVitals))
	{
		return true;
	}

	switch (Probe)
	{
	case ELegacySimulationProbe::DayNight:
		return CVarMigrateDayNight.GetValueOnGameThread() != 0;
	case ELegacySimulationProbe::PlayerVitals:
		return CVarMigrateVitals.GetValueOnGameThread() != 0;
	default:
		return false;
	}
}

bool UWorldSimulationSubsystem::HasCadenceReceiver(const ELegacySimulationProbe Probe) const
{
	const int32 ProbeIndex = ToProbeIndex(Probe);
	if (!CadenceReceivers.IsValidIndex(ProbeIndex))
	{
		return false;
	}

	for (const TWeakObjectPtr<UObject>& Receiver : CadenceReceivers[ProbeIndex])
	{
		if (Receiver.IsValid())
		{
			return true;
		}
	}
	return false;
}

void UWorldSimulationSubsystem::DispatchCadence(const ELegacySimulationProbe Probe)
{
	if (!IsCadenceMigrated(Probe))
	{
		return;
	}

	const int32 ProbeIndex = ToProbeIndex(Probe);
	if (!CadenceReceivers.IsValidIndex(ProbeIndex))
	{
		return;
	}

	const double StepSeconds = GetProbePeriodTicks(Probe) * Clock.GetFixedStepSeconds();
	TArray<TWeakObjectPtr<UObject>>& Receivers = CadenceReceivers[ProbeIndex];
	for (int32 Index = Receivers.Num() - 1; Index >= 0; --Index)
	{
		UObject* ReceiverObject = Receivers[Index].Get();
		if (!ReceiverObject)
		{
			Receivers.RemoveAtSwap(Index);
			continue;
		}

		if (ISimulationCadenceReceiver* Receiver = Cast<ISimulationCadenceReceiver>(ReceiverObject))
		{
			Receiver->HandleSimulationCadence(Probe, StepSeconds);
			++DispatchedCadence[ProbeIndex];
		}
	}
}

bool UWorldSimulationSubsystem::StartReferenceCapture(
	const FString& Label,
	const float DurationSeconds,
	const bool bQuitWhenFinished)
{
	if (bReferenceCaptureActive)
	{
		UE_LOG(LogWorldSimulation, Warning,
			TEXT("A simulation reference capture is already running; stop it before starting another."));
		return false;
	}

	LastReferenceOutputPath = MakeReferenceOutputPath(Label);
	const FString Directory = FPaths::GetPath(LastReferenceOutputPath);
	if (!IFileManager::Get().MakeDirectory(*Directory, true))
	{
		UE_LOG(LogWorldSimulation, Error,
			TEXT("Could not create the simulation reference directory: %s"), *Directory);
		LastReferenceOutputPath.Reset();
		return false;
	}

	ReferenceRows.Reset();
	ReferenceRows.Reserve(8192);
	ReferenceFrameTimesMs.Reset();
	ReferenceFrameTimesMs.Reserve(8192);
	ReferenceStartTelemetry = GetTelemetry();

	FString Header = TEXT("sample,elapsed_s,frame_ms,tick,pending,executed,coalesced,deferred,dropped_s,player_x,player_y,player_z");
	for (int32 Index = 0; Index < static_cast<int32>(ELegacySimulationProbe::Count); ++Index)
	{
		const TCHAR* ProbeName = ToProbeName(static_cast<ELegacySimulationProbe>(Index));
		Header += FString::Printf(
			TEXT(",%s_expected,%s_observed,%s_dispatched,%s_max_gap_ticks"),
			ProbeName, ProbeName, ProbeName, ProbeName);
	}
	ReferenceRows.Add(Header);

	ReferenceCaptureStartSeconds = FPlatformTime::Seconds();
	ReferenceCaptureDurationSeconds = FMath::Max(static_cast<double>(DurationSeconds), 1.0);
	bQuitAfterReferenceCapture = bQuitWhenFinished;
	bReferenceCaptureActive = true;

	UE_LOG(LogWorldSimulation, Display,
		TEXT("Simulation reference capture started: %s (%.1f s, quit=%s)"),
		*LastReferenceOutputPath,
		ReferenceCaptureDurationSeconds,
		bQuitAfterReferenceCapture ? TEXT("true") : TEXT("false"));
	return true;
}

bool UWorldSimulationSubsystem::StopReferenceCapture()
{
	if (!bReferenceCaptureActive)
	{
		UE_LOG(LogWorldSimulation, Warning, TEXT("No simulation reference capture is running."));
		return false;
	}

	FinishReferenceCapture();
	return true;
}

void UWorldSimulationSubsystem::CaptureReferenceSample(const float DeltaSeconds)
{
	const FSimulationTelemetrySnapshot Telemetry = GetTelemetry();
	const double ElapsedSeconds = FPlatformTime::Seconds() - ReferenceCaptureStartSeconds;
	const float FrameMs = DeltaSeconds * 1000.0f;
	ReferenceFrameTimesMs.Add(FrameMs);

	const FVector PlayerLocation = GetReferencePlayerLocation(GetWorld());
	FString Row = FString::Printf(
		TEXT("%d,%.3f,%.3f,%llu,%d,%llu,%llu,%llu,%.6f,%.1f,%.1f,%.1f"),
		ReferenceRows.Num(),
		ElapsedSeconds,
		FrameMs,
		Telemetry.CurrentTick,
		Telemetry.PendingWork,
		Telemetry.ExecutedWork,
		Telemetry.CoalescedWork,
		Telemetry.DeferredWork,
		Telemetry.DroppedTimeSeconds,
		PlayerLocation.X,
		PlayerLocation.Y,
		PlayerLocation.Z);

	for (int32 Index = 0; Index < static_cast<int32>(ELegacySimulationProbe::Count); ++Index)
	{
		const uint64 ExpectedDelta = Telemetry.ExpectedExecutions[Index] >= ReferenceStartTelemetry.ExpectedExecutions[Index]
			? Telemetry.ExpectedExecutions[Index] - ReferenceStartTelemetry.ExpectedExecutions[Index]
			: 0;
		const uint64 ObservedDelta = Telemetry.ObservedExecutions[Index] >= ReferenceStartTelemetry.ObservedExecutions[Index]
			? Telemetry.ObservedExecutions[Index] - ReferenceStartTelemetry.ObservedExecutions[Index]
			: 0;
		Row += FString::Printf(
			TEXT(",%llu,%llu,%llu,%llu"),
			ExpectedDelta,
			ObservedDelta,
			Telemetry.DispatchedCadence[Index],
			Telemetry.MaximumObservedGapTicks[Index]);
	}
	ReferenceRows.Add(Row);
}

void UWorldSimulationSubsystem::FinishReferenceCapture()
{
	if (!bReferenceCaptureActive)
	{
		return;
	}
	bReferenceCaptureActive = false;

	const int32 SampleCount = ReferenceFrameTimesMs.Num();
	TArray<float> SortedFrameTimes = ReferenceFrameTimesMs;
	SortedFrameTimes.Sort();
	const auto Percentile = [&SortedFrameTimes](const float Fraction)
	{
		if (SortedFrameTimes.IsEmpty())
		{
			return 0.0f;
		}
		const int32 Index = FMath::Clamp(
			FMath::CeilToInt(Fraction * SortedFrameTimes.Num()) - 1,
			0,
			SortedFrameTimes.Num() - 1);
		return SortedFrameTimes[Index];
	};

	const bool bSaved = FFileHelper::SaveStringArrayToFile(
		ReferenceRows,
		*LastReferenceOutputPath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	if (bSaved)
	{
		UE_LOG(LogWorldSimulation, Display,
			TEXT("Simulation reference capture written: %s (samples=%d, frame p50=%.3fms p95=%.3fms p99=%.3fms max=%.3fms)"),
			*LastReferenceOutputPath,
			SampleCount,
			Percentile(0.50f),
			Percentile(0.95f),
			Percentile(0.99f),
			Percentile(1.0f));
	}
	else
	{
		UE_LOG(LogWorldSimulation, Error,
			TEXT("Failed to write simulation reference capture: %s"), *LastReferenceOutputPath);
	}

	ReferenceRows.Empty();
	ReferenceFrameTimesMs.Empty();

	if (bQuitAfterReferenceCapture)
	{
		bQuitAfterReferenceCapture = false;
		UE_LOG(LogWorldSimulation, Display, TEXT("Simulation reference complete; requesting application exit."));
		FPlatformMisc::RequestExitWithStatus(false, bSaved ? 0 : 2);
	}
}

FString UWorldSimulationSubsystem::MakeReferenceOutputPath(const FString& Label)
{
	FString SafeLabel;
	SafeLabel.Reserve(Label.Len());
	for (const TCHAR Character : Label)
	{
		SafeLabel.AppendChar(
			FChar::IsAlnum(Character) || Character == TEXT('-') || Character == TEXT('_')
				? Character
				: TEXT('_'));
	}
	if (SafeLabel.IsEmpty())
	{
		SafeLabel = TEXT("reference");
	}

	const FString FileName = FString::Printf(
		TEXT("SimulationReference-%s-%s.csv"),
		*SafeLabel,
		*FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")));
	return FPaths::Combine(
		FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Profiling")),
		FileName);
}

void UWorldSimulationSubsystem::RunFixedStep()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UWorldSimulationSubsystem::RunFixedStep);
	++CurrentTick;

	if (!Settings || !Settings->bEnableShadowScheduler)
	{
		return;
	}

	TArray<FSimulationScheduledWork> DueWork;
	Scheduler.DrainDue(
		CurrentTick,
		Settings->MaxShadowWorkPerStep,
		[](uint64) { return true; },
		DueWork);

	for (const FSimulationScheduledWork& Entry : DueWork)
	{
		const ELegacySimulationProbe Probe = static_cast<ELegacySimulationProbe>(Entry.Work.WorkType);
		const int32 ProbeIndex = ToProbeIndex(Probe);
		if (ProbeIndex < 0 || ProbeIndex >= static_cast<int32>(ExpectedExecutions.Num()))
		{
			continue;
		}

		++ExpectedExecutions[ProbeIndex];
		++ExecutedWork;
		DispatchCadence(Probe);
		ScheduleNextShadowWork(Probe);
	}
}

void UWorldSimulationSubsystem::ScheduleInitialShadowWork()
{
	if (!Settings || !Settings->bEnableShadowScheduler)
	{
		return;
	}

	for (int32 ProbeIndex = 0; ProbeIndex < static_cast<int32>(ELegacySimulationProbe::Count); ++ProbeIndex)
	{
		const ELegacySimulationProbe Probe = static_cast<ELegacySimulationProbe>(ProbeIndex);
		FSimulationWorkKey Work;
		Work.PartitionId = ShadowPartitionId;
		Work.WorkType = static_cast<uint32>(Probe);
		Work.StableTargetId = static_cast<uint64>(ProbeIndex);
		Scheduler.Schedule(CurrentTick + GetProbePeriodTicks(Probe), ESimulationPriority::Low, Work);
	}
}

void UWorldSimulationSubsystem::ScheduleNextShadowWork(const ELegacySimulationProbe Probe)
{
	FSimulationWorkKey Work;
	Work.PartitionId = ShadowPartitionId;
	Work.WorkType = static_cast<uint32>(Probe);
	Work.StableTargetId = static_cast<uint64>(ToProbeIndex(Probe));
	Scheduler.Schedule(CurrentTick + GetProbePeriodTicks(Probe), ESimulationPriority::Low, Work);
}

int32 UWorldSimulationSubsystem::GetProbePeriodTicks(const ELegacySimulationProbe Probe) const
{
	check(Settings);
	switch (Probe)
	{
	case ELegacySimulationProbe::WorldStreaming:
		return FMath::Max(Settings->WorldStreamingPeriodTicks, 1);
	case ELegacySimulationProbe::DayNight:
		return FMath::Max(Settings->DayNightPeriodTicks, 1);
	case ELegacySimulationProbe::PlayerVitals:
		return FMath::Max(Settings->PlayerVitalsPeriodTicks, 1);
	case ELegacySimulationProbe::MobSpawner:
		return FMath::Max(Settings->MobSpawnerPeriodTicks, 1);
	case ELegacySimulationProbe::MobUpdate:
		return FMath::Max(Settings->MobUpdatePeriodTicks, 1);
	case ELegacySimulationProbe::MobSunlight:
		return FMath::Max(Settings->MobSunlightPeriodTicks, 1);
	default:
		return 1;
	}
}
