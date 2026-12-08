// Copyright MinecraftDeWish. All Rights Reserved.

#include "SQuickFPSControlComboButton.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "HAL/IConsoleManager.h"
#include "Styling/AppStyle.h"
#include "Textures/SlateIcon.h"
#include "UnrealClient.h"
#include "ViewportClient.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "QuickFPSControl"

namespace
{
	/** High enough to cover any practical cap; also guards against typo values. */
	constexpr int32 MaxSupportedFPS = 10000;

	IConsoleVariable* FindMaxFPSVariable()
	{
		return IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
	}

	FCommonViewportClient* GetStatViewportClient()
	{
		if (GStatProcessingViewportClient)
		{
			return GStatProcessingViewportClient;
		}

		if (GEngine)
		{
			return GEngine->GameViewport;
		}

		return nullptr;
	}
}

void SQuickFPSControlComboButton::Construct(const FArguments& InArgs)
{
	ChildSlot
	[
		SNew(SComboButton)
		.ComboButtonStyle(FAppStyle::Get(), "ToolbarComboButton")
		.ToolTipText(LOCTEXT("ButtonToolTip", "Choose the maximum frame rate and toggle the FPS overlay."))
		.OnGetMenuContent(this, &SQuickFPSControlComboButton::BuildMenu)
		.ButtonContent()
		[
			SNew(STextBlock)
			.Text(this, &SQuickFPSControlComboButton::GetButtonLabel)
		]
	];

	LastKnownMaxFPS = GetCurrentMaxFPS();
	LastKnownEngine = GEngine;

	RegisterActiveTimer(0.25f, FWidgetActiveTimerDelegate::CreateSP(this, &SQuickFPSControlComboButton::RefreshButton));
}

TSharedRef<SWidget> SQuickFPSControlComboButton::BuildMenu()
{
	FMenuBuilder MenuBuilder(
		/*bInShouldCloseWindowAfterMenuSelection=*/true,
		nullptr,
		nullptr,
		/*bInCloseSelfOnly=*/false,
		&FAppStyle::Get(),
		/*bInSearchable=*/false);

	MenuBuilder.BeginSection(TEXT("QuickFPSControlPresets"), LOCTEXT("FrameRateCapSection", "Frame Rate Cap"));

	MenuBuilder.AddMenuEntry(
		LOCTEXT("UncappedLabel", "Uncapped"),
		LOCTEXT("UncappedToolTip", "Remove the frame rate cap (t.MaxFPS 0) and temporarily disable frame-rate smoothing."),
		FSlateIcon(),
		FUIAction(
			FExecuteAction::CreateSP(this, &SQuickFPSControlComboButton::ApplyMaxFPS, 0),
			FCanExecuteAction(),
			FIsActionChecked::CreateSP(this, &SQuickFPSControlComboButton::IsCurrentMaxFPS, 0)),
		NAME_None,
		EUserInterfaceActionType::RadioButton);

	static const int32 Presets[] = { 30, 60, 120, 144, 240 };
	for (const int32 Preset : Presets)
	{
		MenuBuilder.AddMenuEntry(
			FText::Format(LOCTEXT("PresetLabelFormat", "{0} FPS"), FText::AsNumber(Preset)),
			FText::Format(LOCTEXT("PresetToolTipFormat", "Cap the frame rate at {0} FPS."), FText::AsNumber(Preset)),
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateSP(this, &SQuickFPSControlComboButton::ApplyMaxFPS, Preset),
				FCanExecuteAction(),
				FIsActionChecked::CreateSP(this, &SQuickFPSControlComboButton::IsCurrentMaxFPS, Preset)),
			NAME_None,
			EUserInterfaceActionType::RadioButton);
	}

	MenuBuilder.EndSection();

	MenuBuilder.BeginSection(TEXT("QuickFPSControlCustom"), LOCTEXT("CustomCapSection", "Custom Cap"));
	MenuBuilder.AddWidget(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(FMargin(4.0f, 0.0f))
		[
			SNew(STextBlock)
			.Text(LOCTEXT("MaxFPSLabel", "Max FPS"))
		]
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		.VAlign(VAlign_Center)
		.Padding(FMargin(4.0f, 0.0f))
		[
			SAssignNew(CustomFPSSpinBox, SSpinBox<int32>)
			.MinValue(0)
			.MaxValue(MaxSupportedFPS)
			.Value(GetCurrentMaxFPS())
			.ToolTipText(LOCTEXT("MaxFPSToolTip", "Maximum frames per second. 0 removes the cap."))
			.OnValueCommitted(this, &SQuickFPSControlComboButton::OnCustomValueCommitted)
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(FMargin(4.0f, 0.0f))
		[
			SNew(SButton)
			.OnClicked(this, &SQuickFPSControlComboButton::OnApplyCustomClicked)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("ApplyButton", "Apply"))
			]
		],
		FText::GetEmpty(),
		/*bInNoIndent=*/true);
	MenuBuilder.EndSection();

	MenuBuilder.BeginSection(TEXT("QuickFPSControlDisplay"), LOCTEXT("DisplaySection", "Display"));
	MenuBuilder.AddMenuEntry(
		LOCTEXT("ShowFPSLabel", "Show FPS"),
		LOCTEXT("ShowFPSToolTip", "Toggle the viewport stat fps overlay."),
		FSlateIcon(),
		FUIAction(
			FExecuteAction::CreateSP(this, &SQuickFPSControlComboButton::ToggleShowFPS),
			FCanExecuteAction(),
			FIsActionChecked::CreateSP(this, &SQuickFPSControlComboButton::IsShowFPSEnabled)),
		NAME_None,
		EUserInterfaceActionType::Check);
	MenuBuilder.EndSection();

	return MenuBuilder.MakeWidget();
}

FText SQuickFPSControlComboButton::GetButtonLabel() const
{
	const int32 MaxFPS = GetCurrentMaxFPS();
	if (MaxFPS <= 0)
	{
		return LOCTEXT("FPSUncappedLabel", "FPS: Uncapped");
	}

	return FText::Format(LOCTEXT("FPSCappedLabelFormat", "FPS: {0}"), FText::AsNumber(MaxFPS));
}

int32 SQuickFPSControlComboButton::GetCurrentMaxFPS() const
{
	if (const IConsoleVariable* MaxFPSVariable = FindMaxFPSVariable())
	{
		return FMath::RoundToInt(MaxFPSVariable->GetFloat());
	}

	if (GEngine)
	{
		return FMath::RoundToInt(GEngine->GetMaxFPS());
	}

	return 0;
}

void SQuickFPSControlComboButton::ApplyMaxFPS(int32 NewMaxFPS)
{
	const int32 ClampedMaxFPS = FMath::Clamp(NewMaxFPS, 0, MaxSupportedFPS);

	if (GEngine)
	{
		// Preserves the CVar's current set priority so the toolbar still overrides
		// console/ini values instead of being silently ignored.
		GEngine->SetMaxFPS(static_cast<float>(ClampedMaxFPS));
	}
	else if (IConsoleVariable* MaxFPSVariable = FindMaxFPSVariable())
	{
		MaxFPSVariable->Set(static_cast<float>(ClampedMaxFPS), ECVF_SetByCode);
	}

	ApplySmoothingOverride(ClampedMaxFPS);

	if (CustomFPSSpinBox.IsValid())
	{
		CustomFPSSpinBox->SetValue(ClampedMaxFPS);
	}

	LastKnownMaxFPS = ClampedMaxFPS;
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SQuickFPSControlComboButton::ApplySmoothingOverride(int32 MaxFPS)
{
	if (!GEngine)
	{
		return;
	}

	bool bDisableSmoothing = (MaxFPS <= 0);
	if (!bDisableSmoothing && GEngine->bSmoothFrameRate)
	{
		const float SmoothingUpperBound = GEngine->SmoothedFrameRateRange.GetUpperBoundValue();
		bDisableSmoothing = (SmoothingUpperBound > 0.0f) && (static_cast<float>(MaxFPS) > SmoothingUpperBound);
	}

	// Equivalent to temporarily setting bSmoothFrameRate=false, but uses the engine's
	// supported transient override so the project setting is never stomped.
	GEngine->bForceDisableFrameRateSmoothing = bDisableSmoothing;
}

bool SQuickFPSControlComboButton::IsCurrentMaxFPS(int32 MaxFPS) const
{
	return GetCurrentMaxFPS() == MaxFPS;
}

void SQuickFPSControlComboButton::OnCustomValueCommitted(int32 NewValue, ETextCommit::Type CommitType)
{
	if (CommitType != ETextCommit::OnCleared)
	{
		ApplyMaxFPS(NewValue);
	}
}

FReply SQuickFPSControlComboButton::OnApplyCustomClicked()
{
	if (CustomFPSSpinBox.IsValid())
	{
		ApplyMaxFPS(CustomFPSSpinBox->GetValue());
	}

	return FReply::Handled();
}

void SQuickFPSControlComboButton::ToggleShowFPS()
{
	if (!GEngine)
	{
		return;
	}

	if (FCommonViewportClient* ViewportClient = GetStatViewportClient())
	{
		// Same code path as the viewport "Stat" menu.
		GEngine->ExecEngineStat(nullptr, ViewportClient, TEXT("FPS"));
	}
}

bool SQuickFPSControlComboButton::IsShowFPSEnabled() const
{
	if (const FCommonViewportClient* ViewportClient = GetStatViewportClient())
	{
		return ViewportClient->IsStatEnabled(TEXT("FPS"));
	}

	return false;
}

EActiveTimerReturnType SQuickFPSControlComboButton::RefreshButton(double InCurrentTime, float InDeltaTime)
{
	const int32 CurrentMaxFPS = GetCurrentMaxFPS();

	if (LastKnownEngine != GEngine)
	{
		LastKnownEngine = GEngine;
		ApplySmoothingOverride(CurrentMaxFPS);
	}

	if (CurrentMaxFPS != LastKnownMaxFPS)
	{
		LastKnownMaxFPS = CurrentMaxFPS;
		ApplySmoothingOverride(CurrentMaxFPS);
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	return EActiveTimerReturnType::Continue;
}

#undef LOCTEXT_NAMESPACE
