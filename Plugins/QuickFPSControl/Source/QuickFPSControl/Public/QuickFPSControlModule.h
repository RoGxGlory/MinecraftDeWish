// Copyright MinecraftDeWish. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

/**
 * Editor module for the Quick FPS Control plugin.
 *
 * Registers a combo button in the Level Editor "Play" toolbar that exposes
 * t.MaxFPS presets, a custom cap, and a stat fps toggle.
 */
class FQuickFPSControlModule : public IModuleInterface
{
public:
	//~ Begin IModuleInterface
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	//~ End IModuleInterface

private:
	/** Adds the Quick FPS Control widget to the Level Editor Play toolbar. */
	void RegisterMenus();
};
