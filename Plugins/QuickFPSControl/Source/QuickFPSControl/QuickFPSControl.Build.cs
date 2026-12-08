// Copyright MinecraftDeWish. All Rights Reserved.

using UnrealBuildTool;

public class QuickFPSControl : ModuleRules
{
	public QuickFPSControl(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"InputCore",
				"ToolMenus",
				"UnrealEd",
				"EditorStyle",
			}
		);
	}
}
