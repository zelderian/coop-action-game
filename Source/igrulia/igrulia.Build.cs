// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class igrulia : ModuleRules
{
	public igrulia(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"AnimationCore",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"DeveloperSettings",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"igrulia",
			"igrulia/Variant_Platforming",
			"igrulia/Variant_Platforming/Animation",
			"igrulia/Variant_Combat",
			"igrulia/Variant_Combat/AI",
			"igrulia/Variant_Combat/Animation",
			"igrulia/Variant_Combat/Gameplay",
			"igrulia/Variant_Combat/Interfaces",
			"igrulia/Variant_Combat/UI",
			"igrulia/Variant_SideScrolling",
			"igrulia/Variant_SideScrolling/AI",
			"igrulia/Variant_SideScrolling/Gameplay",
			"igrulia/Variant_SideScrolling/Interfaces",
			"igrulia/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
