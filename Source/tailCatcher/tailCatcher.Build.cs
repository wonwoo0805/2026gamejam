// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class tailCatcher : ModuleRules
{
	public tailCatcher(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"GameplayTasks",
			"NavigationSystem",
			"SlateCore",
            "Slate"
        });

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"tailCatcher",
			"tailCatcher/Variant_Horror",
			"tailCatcher/Variant_Horror/UI",
			"tailCatcher/Variant_Shooter",
			"tailCatcher/Variant_Shooter/AI",
			"tailCatcher/Variant_Shooter/UI",
			"tailCatcher/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
