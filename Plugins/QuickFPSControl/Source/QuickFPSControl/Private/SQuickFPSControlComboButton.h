// Copyright MinecraftDeWish. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Types/SlateEnums.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class UEngine;
template <typename NumericType>
class SSpinBox;

/**
 * Toolbar combo button showing the current t.MaxFPS cap.
 *
 * The dropdown contains the Uncapped and preset entries, a numeric field for
 * an arbitrary cap, and a checkbox that toggles the viewport FPS overlay.
 */
class SQuickFPSControlComboButton : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQuickFPSControlComboButton) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	/** Builds the dropdown menu when the combo button is opened. */
	TSharedRef<SWidget> BuildMenu();

	/** Label rendered on the toolbar button. */
	FText GetButtonLabel() const;

	/** Reads the active cap from t.MaxFPS (0 means uncapped). */
	int32 GetCurrentMaxFPS() const;

	/** Applies a cap to the engine and updates the UI. */
	void ApplyMaxFPS(int32 NewMaxFPS);

	/**
	 * Keeps frame-rate smoothing from overriding the requested cap.
	 * Uses UEngine::bForceDisableFrameRateSmoothing so the project's
	 * bSmoothFrameRate setting is never permanently modified.
	 */
	void ApplySmoothingOverride(int32 MaxFPS);

	bool IsCurrentMaxFPS(int32 MaxFPS) const;

	void OnCustomValueCommitted(int32 NewValue, ETextCommit::Type CommitType);
	FReply OnApplyCustomClicked();

	void ToggleShowFPS();
	bool IsShowFPSEnabled() const;

	/** Polls the CVar so the button label follows changes made outside this menu. */
	EActiveTimerReturnType RefreshButton(double InCurrentTime, float InDeltaTime);

	/** Spin box currently embedded in the open dropdown, if any. */
	TSharedPtr<SSpinBox<int32>> CustomFPSSpinBox;

	int32 LastKnownMaxFPS = -1;

	/** Used to re-apply the smoothing override if the active engine changes. */
	const UEngine* LastKnownEngine = nullptr;
};
