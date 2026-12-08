// Copyright MinecraftDeWish. All Rights Reserved.

#include "QuickFPSControlModule.h"

#include "SQuickFPSControlComboButton.h"
#include "ToolMenus.h"

DEFINE_LOG_CATEGORY_STATIC(LogQuickFPSControl, Log, All);

void FQuickFPSControlModule::StartupModule()
{
	UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FQuickFPSControlModule::RegisterMenus));
}

void FQuickFPSControlModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);
}

void FQuickFPSControlModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	UToolMenus* ToolMenus = UToolMenus::Get();
	if (!ToolMenus)
	{
		return;
	}

	UToolMenu* PlayToolbar = ToolMenus->ExtendMenu(TEXT("LevelEditor.LevelEditorToolBar.PlayToolBar"));
	if (!PlayToolbar)
	{
		UE_LOG(LogQuickFPSControl, Warning,
			TEXT("Could not extend LevelEditor.LevelEditorToolBar.PlayToolBar. The Quick FPS Control button will not be displayed."));
		return;
	}

	FToolMenuSection& PlaySection = PlayToolbar->FindOrAddSection(TEXT("Play"));
	PlaySection.AddSeparator(NAME_None);
	PlaySection.AddEntry(FToolMenuEntry::InitWidget(
		TEXT("QuickFPSControl"),
		SNew(SQuickFPSControlComboButton),
		FText::GetEmpty(),
		/*bNoIndent=*/true));
}

IMPLEMENT_MODULE(FQuickFPSControlModule, QuickFPSControl)
