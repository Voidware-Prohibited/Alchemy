// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "StructsPhase.h"
#include "Engine/DataAsset.h"
#include "AlchemyInstallerWorkflowDataAsset.generated.h"

/**
 * Defines the complete Alchemy installation workflow, dual URI protocol registrations
 * (Game deep-links vs. Aether Launcher deep-links), and background presentation rules.
 */
UCLASS(BlueprintType)
class ALCHEMY_API UAlchemyInstallerWorkflowDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Global unattended override: forces Home -> Finalize to run without user prompts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Workflow")
	bool bGlobalUnattendedMode = false;

	// ========================================================================
	// Boot Phases (Distinct Structs for PreLoading vs. Loading)
	// ========================================================================

	/** Phase 1: EarlyStartupScreen Slate widget settings before UGameInstance starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boot Phases|1. PreLoading")
	FAlchemyPreLoadingPhaseConfig PreLoadingConfig;

	/** Phase 2: Widget-only Loading settings while streaming the "Workflow" asset bundle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boot Phases|2. Loading")
	FAlchemyLoadingPhaseConfig LoadingConfig;

	// ========================================================================
	// Main Workflow Phases (Level / Camera / Interactive Capable)
	// ========================================================================

	/** Interactive or unattended phases starting from Home through Finalize. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Workflow Phases", meta = (ForceInlineRow))
	TMap<EAlchemyInstallPhase, FAlchemyPhaseDefinition> WorkflowPhases;

	// ========================================================================
	// Shared Background Install Presentation (InstallPrereqs -> Finalize)
	// ========================================================================

	/** Presentation mode used across InstallPrereqs -> Finalize (or Loading -> Finalize if unattended). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background Presentation")
	EAlchemyPresentationMode BackgroundInstallMode = EAlchemyPresentationMode::ProgressOnly;

	/** Polymorphic payload (Progress, VideoPlaylist, Slideshow, or MiniGame) for background install phases. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background Presentation", meta = (BaseStruct = "/Script/Alchemy.AlchemyPresentationConfig", ExcludeBaseStruct))
	FInstancedStruct BackgroundPresentationConfig;

	// ========================================================================
	// Platform Integration & Dual URI Protocols (Game vs. Aether Launcher)
	// ========================================================================

	/** Display name used for shortcuts and default install directory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration")
	FString AppDisplayName = TEXT("Alchemy");

	/** Relative path from InstallDestinationDirectory to the Game executable (or .app bundle on macOS). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|Game Protocol")
	FString GameRelativeExecutable = TEXT("Alchemy/Binaries/Win64/AlchemyClient.exe");

	/** URI scheme for launching the Game directly with parameters (e.g., "alchemy://join?ip=1.2.3.4:7777&token=xyz"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|Game Protocol")
	FString GameProtocolScheme = TEXT("alchemy");

	/** Human-readable description for the Game URI protocol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|Game Protocol")
	FString GameProtocolDescription = TEXT("Alchemy Game Direct Launch Protocol");

	/** Relative path from InstallDestinationDirectory to the Aether Launcher executable (or .app bundle on macOS). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|Launcher Protocol")
	FString LauncherRelativeExecutable = TEXT("Aether/AetherLauncher.exe");

	/** URI scheme for opening the Aether Launcher to a specific section/sub-section (e.g., "aether://store/mods"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|Launcher Protocol")
	FString LauncherProtocolScheme = TEXT("aether");

	/** Human-readable description for the Aether Launcher URI protocol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|Launcher Protocol")
	FString LauncherProtocolDescription = TEXT("Aether Launcher Navigation Protocol");

	/** File extension associated with Aether Launcher (e.g., ".alchemyreplay"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|File Association")
	FString FileExtension = TEXT(".alchemyreplay");

	/** Programmatic identifier for file association. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|File Association")
	FString FileProgId = TEXT("Alchemy.ReplayFile");

	/** MIME type for file association. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Platform Integration|File Association")
	FString FileMimeType = TEXT("application/x-alchemy-replay");

	// ========================================================================
	// Helpers
	// ========================================================================

	/** Helper to check whether a given phase is a display-only boot phase. */
	UFUNCTION(BlueprintPure, Category = "Workflow")
	static bool IsNonInteractiveBootPhase(EAlchemyInstallPhase Phase)
	{
		return Phase == EAlchemyInstallPhase::PreLoading || Phase == EAlchemyInstallPhase::Loading;
	}
	
	/** Helper to check whether a given phase is a display-only boot phase. */
	UFUNCTION(BlueprintPure, Category = "Workflow")
	static bool IsBootPhase(EAlchemyInstallPhase Phase)
	{
		return Phase == EAlchemyInstallPhase::PreLoading || Phase == EAlchemyInstallPhase::Loading;
	}

	/** Retrieves a full workflow phase definition (Home through Finalize). */
	UFUNCTION(BlueprintPure, Category = "Workflow")
	bool GetWorkflowPhaseDefinition(EAlchemyInstallPhase Phase, FAlchemyPhaseDefinition& OutDefinition) const
	{
		if (IsBootPhase(Phase))
		{
			return false;
		}
		if (const FAlchemyPhaseDefinition* Found = WorkflowPhases.Find(Phase))
		{
			OutDefinition = *Found;
			return true;
		}
		return false;
	}

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("InstallerWorkflow"), GetFName());
	}

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
