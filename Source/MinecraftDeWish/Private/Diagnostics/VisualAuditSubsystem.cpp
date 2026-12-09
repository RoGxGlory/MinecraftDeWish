#include "Diagnostics/VisualAuditSubsystem.h"

#include "DayNightCycleSystem.h"
#include "MobCharacter.h"
#include "MobSpawnerSystem.h"
#include "WorldGenerator.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	AWorldGenerator* FindGenerator(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<AWorldGenerator> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}
}

void UVisualAuditSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (FParse::Param(FCommandLine::Get(), TEXT("VisualAudit")))
	{
		StartAudit();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("NightRotate")))
	{
		StartNightRotationAudit();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("DawnRotate")))
	{
		bDawnRotationMode = true;
		StartNightRotationAudit();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FlickerCheck")))
	{
		StartFlickerCheck();
	}
}

void UVisualAuditSubsystem::StartFlickerCheck()
{
	if (bRunning)
	{
		return;
	}

	AuditWorld = GetWorld();
	Generator = FindGenerator(AuditWorld.Get());
	if (!AuditWorld.IsValid() || !Generator.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("VisualAudit: no world/generator; flicker check aborted."));
		return;
	}

	FlickerIndex = 0;
	bRunning = true;
	ApplyWeather(0);
	ApplyTime(0.03f);

	if (APlayerController* PC = AuditWorld->GetFirstPlayerController())
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		PC->SetControlRotation(FRotator(6.0f, 0.0f, 0.0f));
	}

	UE_LOG(LogTemp, Display, TEXT("VisualAudit: flicker check started."));
	AuditWorld->GetTimerManager().SetTimer(
		StepTimer, this, &UVisualAuditSubsystem::FlickerStep, 3.0f, false);
}

void UVisualAuditSubsystem::FlickerStep()
{
	if (!bRunning || !AuditWorld.IsValid())
	{
		return;
	}

	if (FlickerIndex >= 10)
	{
		AuditWorld->GetTimerManager().SetTimer(
			StepTimer, this, &UVisualAuditSubsystem::Finish, 1.0f, false);
		return;
	}

	Capture(FString::Printf(TEXT("20-flicker-%02d"), FlickerIndex));
	++FlickerIndex;
	AuditWorld->GetTimerManager().SetTimer(
		StepTimer, this, &UVisualAuditSubsystem::FlickerStep, 0.5f, false);
}

void UVisualAuditSubsystem::StartNightRotationAudit(const float StepDelaySeconds)
{
	if (bRunning)
	{
		return;
	}

	AuditWorld = GetWorld();
	Generator = FindGenerator(AuditWorld.Get());
	if (!AuditWorld.IsValid() || !Generator.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("VisualAudit: no world/generator; night rotation audit aborted."));
		return;
	}

	StepDelay = FMath::Max(StepDelaySeconds, 0.5f);
	NightStepIndex = 0;
	bAwaitingCapture = false;
	bRunning = true;

	// Lock the camera so the only thing that can change between captures is the sky itself.
	if (APlayerController* PC = AuditWorld->GetFirstPlayerController())
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		PC->SetControlRotation(FRotator(18.0f, 0.0f, 0.0f));
	}

	ApplyWeather(0);
	UE_LOG(LogTemp, Display, TEXT("VisualAudit: night rotation audit started (delay %.1fs)."), StepDelay);

	AuditWorld->GetTimerManager().SetTimer(
		StepTimer, this, &UVisualAuditSubsystem::NightRotationStep, StepDelay, false);
}

void UVisualAuditSubsystem::NightRotationStep()
{
	static const float Times[] = { 0.6667f, 0.7083f, 0.75f, 0.7917f };
	static const float DawnTimes[] = { 0.9583f, 0.0f, 0.0417f, 0.0833f };
	static const TCHAR* Names[] = {
		TEXT("07-night-2200"),
		TEXT("08-night-2300"),
		TEXT("09-night-0000"),
		TEXT("10-night-0100")
	};
	static const TCHAR* DawnNames[] = {
		TEXT("11-dawn-0500"),
		TEXT("12-dawn-0600"),
		TEXT("13-dawn-0700"),
		TEXT("14-dawn-0800")
	};

	const float* TimeTable = bDawnRotationMode ? DawnTimes : Times;
	const TCHAR* const* NameTable = bDawnRotationMode ? DawnNames : Names;

	if (!bRunning || !AuditWorld.IsValid())
	{
		return;
	}

	if (NightStepIndex >= static_cast<int32>(UE_ARRAY_COUNT(Times)))
	{
		AuditWorld->GetTimerManager().SetTimer(
			StepTimer, this, &UVisualAuditSubsystem::Finish, 1.0f, false);
		return;
	}

	if (!bAwaitingCapture)
	{
		ApplyTime(TimeTable[NightStepIndex]);
		bAwaitingCapture = true;
		AuditWorld->GetTimerManager().SetTimer(
			StepTimer, this, &UVisualAuditSubsystem::NightRotationStep, StepDelay, false);
		return;
	}

	Capture(NameTable[NightStepIndex]);
	bAwaitingCapture = false;
	++NightStepIndex;
	AuditWorld->GetTimerManager().SetTimer(
		StepTimer, this, &UVisualAuditSubsystem::NightRotationStep, 0.2f, false);
}

void UVisualAuditSubsystem::Deinitialize()
{
	if (UWorld* World = AuditWorld.Get())
	{
		World->GetTimerManager().ClearTimer(StepTimer);
	}
	Super::Deinitialize();
}

bool UVisualAuditSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UVisualAuditSubsystem::StartAudit(const float StepDelaySeconds)
{
	if (bRunning)
	{
		return;
	}

	AuditWorld = GetWorld();
	Generator = FindGenerator(AuditWorld.Get());
	if (!AuditWorld.IsValid() || !Generator.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("VisualAudit: no world/generator; aborting."));
		return;
	}

	StepDelay = FMath::Max(StepDelaySeconds, 0.5f);
	StepIndex = 0;
	bRunning = true;

	if (IConsoleVariable* ForceWeather =
		IConsoleManager::Get().FindConsoleVariable(TEXT("mdw.Env.ForceWeatherVisuals")))
	{
		ForceWeather->Set(1, ECVF_SetByCode);
	}

	// Lock the camera so all presets are captured from the same point of view.
	if (APlayerController* PC = AuditWorld->GetFirstPlayerController())
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		PC->SetControlRotation(FRotator(6.0f, 0.0f, 0.0f));
	}

	IFileManager::Get().MakeDirectory(
		*FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots/VisualAudit")),
		true);

	UE_LOG(LogTemp, Display, TEXT("VisualAudit: started (delay %.1fs)."), StepDelay);
	AuditWorld->GetTimerManager().SetTimer(
		StepTimer, this, &UVisualAuditSubsystem::AdvanceStep, StepDelay, false);
}

void UVisualAuditSubsystem::AdvanceStep()
{
	if (!bRunning || !AuditWorld.IsValid())
	{
		return;
	}

	if (!bAwaitingCapture)
	{
		ApplyPreset(StepIndex);
		bAwaitingCapture = true;
		AuditWorld->GetTimerManager().SetTimer(
			StepTimer, this, &UVisualAuditSubsystem::AdvanceStep, StepDelay, false);
		return;
	}

	static const TCHAR* CaptureNames[] = {
		TEXT("01-noon-clear"),
		TEXT("02-night-clear"),
		TEXT("03-noon-rain"),
		TEXT("04-noon-fog"),
		TEXT("05-dusk-ash"),
		TEXT("06-mobs")
	};
	if (StepIndex >= 0 && StepIndex < UE_ARRAY_COUNT(CaptureNames))
	{
		Capture(CaptureNames[StepIndex]);
	}
	bAwaitingCapture = false;

	// Give the screenshot one full frame before changing the next preset.
	AuditWorld->GetTimerManager().SetTimer(
		StepTimer, this, &UVisualAuditSubsystem::AdvanceToNextPreset, 0.1f, false);
}

void UVisualAuditSubsystem::ApplyPreset(const int32 PresetIndex)
{
	switch (PresetIndex)
	{
	case 0:
		ApplyTime(0.25f);
		ApplyWeather(0);
		break;
	case 1:
		ApplyTime(0.72f);
		ApplyWeather(0);
		break;
	case 2:
		ApplyTime(0.25f);
		ApplyWeather(2);
		break;
	case 3:
		ApplyTime(0.25f);
		ApplyWeather(3);
		break;
	case 4:
		ApplyTime(0.44f);
		ApplyWeather(4);
		break;
	case 5:
		ApplyTime(0.25f);
		ApplyWeather(0);
		SpawnShowcaseMobs();
		break;
	default:
		break;
	}
}

void UVisualAuditSubsystem::AdvanceToNextPreset()
{
	++StepIndex;
	if (StepIndex >= 6)
	{
		AuditWorld->GetTimerManager().SetTimer(
			StepTimer, this, &UVisualAuditSubsystem::Finish, 1.0f, false);
		return;
	}

	ApplyPreset(StepIndex);
	bAwaitingCapture = true;
	AuditWorld->GetTimerManager().SetTimer(
		StepTimer, this, &UVisualAuditSubsystem::AdvanceStep, StepDelay, false);
}

void UVisualAuditSubsystem::ApplyTime(const float TimeOfDay)
{
	if (AWorldGenerator* WorldGen = Generator.Get())
	{
		UDayNightCycleSystem* DayNight = WorldGen->DayNightCycleSystem;
		if (!DayNight)
		{
			DayNight = WorldGen->FindComponentByClass<UDayNightCycleSystem>();
			if (DayNight)
			{
				WorldGen->DayNightCycleSystem = DayNight;
				UE_LOG(LogTemp, Display, TEXT("VisualAudit: resolved day/night via component search."));
			}
		}
		if (DayNight)
		{
			DayNight->SetTimeOfDay(TimeOfDay);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("VisualAudit: no day/night component found."));
		}
	}
}

void UVisualAuditSubsystem::ApplyWeather(const int32 WeatherIndex)
{
	if (AWorldGenerator* WorldGen = Generator.Get())
	{
		UDayNightCycleSystem* DayNight = WorldGen->DayNightCycleSystem;
		if (!DayNight)
		{
			DayNight = WorldGen->FindComponentByClass<UDayNightCycleSystem>();
			WorldGen->DayNightCycleSystem = DayNight;
		}
		if (DayNight)
		{
			DayNight->SetWeather(
				static_cast<EWeatherState>(FMath::Clamp(WeatherIndex, 0, 4)),
				/*bImmediate=*/true);
		}
	}
}

void UVisualAuditSubsystem::SpawnShowcaseMobs()
{
	AWorldGenerator* WorldGen = Generator.Get();
	UWorld* World = AuditWorld.Get();
	if (!WorldGen || !World || !WorldGen->MobSpawnerSystem)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Player = PC ? PC->GetPawn() : nullptr;
	if (!Player)
	{
		UE_LOG(LogTemp, Warning, TEXT("VisualAudit: no player pawn; mob showcase skipped."));
		return;
	}

	const FVector Forward = Player->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
	const FVector Base = Player->GetActorLocation() + Forward * 700.0f + FVector(0, 0, 100.0f);

	const EMobType Types[] = {
		EMobType::RockElemental,
		EMobType::EyeElemental,
		EMobType::Spider,
		EMobType::Creeper
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Types); ++Index)
	{
		const EMobType Type = Types[Index];
		const TSubclassOf<AMobCharacter> MobClass = WorldGen->MobSpawnerSystem->MobClasses.FindRef(Type);
		if (!MobClass)
		{
			continue;
		}
		const FVector Offset = Right * ((Index - 1.5f) * 220.0f);
		WorldGen->MobSpawnerSystem->SpawnMob(MobClass, Base + Offset);
	}
}

void UVisualAuditSubsystem::Capture(const FString& Name)
{
	const FString Path = FPaths::Combine(
		FPaths::ProjectSavedDir(),
		TEXT("Screenshots/VisualAudit"),
		Name + TEXT(".png"));
	float ClockTime = -1.0f;
	if (AWorldGenerator* WorldGen = Generator.Get())
	{
		UDayNightCycleSystem* DayNight = WorldGen->DayNightCycleSystem;
		if (!DayNight)
		{
			DayNight = WorldGen->FindComponentByClass<UDayNightCycleSystem>();
		}
		if (DayNight)
		{
			ClockTime = DayNight->TimeOfDay;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("VisualAudit: capture %s (TimeOfDay=%.3f)"), *Path, ClockTime);
	FScreenshotRequest::RequestScreenshot(Path, false, false);
}

void UVisualAuditSubsystem::Finish()
{
	bRunning = false;
	UE_LOG(LogTemp, Display, TEXT("VisualAudit: complete; exiting."));
	FPlatformMisc::RequestExitWithStatus(false, 0);
}

namespace
{
	FAutoConsoleCommandWithWorld GVisualAuditCommand(
		TEXT("mdw.VisualAudit"),
		TEXT("Run the automated visual audit (time, weather, fog, rain, mobs, screenshots)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld* World)
			{
				UVisualAuditSubsystem* Audit =
					World ? World->GetSubsystem<UVisualAuditSubsystem>() : nullptr;
				if (Audit)
				{
					Audit->StartAudit();
				}
			}));
}


