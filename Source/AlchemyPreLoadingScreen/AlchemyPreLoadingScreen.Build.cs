// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class AlchemyPreLoadingScreen : ModuleRules
{
	public AlchemyPreLoadingScreen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(["Core", "CoreUObject", "Engine", "PreLoadScreen"]);
		
		PrivateDependencyModuleNames.AddRange(["PakFile", "Slate", "SlateCore", "InputCore", "AssetRegistry"]);
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
