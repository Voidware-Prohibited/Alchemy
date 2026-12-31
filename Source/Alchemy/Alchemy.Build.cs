// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class Alchemy : ModuleRules
{
	public Alchemy(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(["Core", "CoreUObject", "Engine", "DeveloperSettings", "InputCore", "EnhancedInput", "UMG", "CommonUI", "GameplayTags", "MediaAssets"] );

		PrivateDependencyModuleNames.AddRange(["Slate", "SlateCore", "ApplicationCore", "PreLoadScreen"] );

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
