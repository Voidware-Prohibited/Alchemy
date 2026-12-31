#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"
#include "CommonActivatableWidget.h"
#include "EnumsCommon.h"
#include "EnumsPresentation.h"
#include "StructsCommon.h"
#include "StructsPhase.generated.h"

/**
 * Unique configuration for Phase 1: PreLoading (EarlyStartupScreen Slate widget only).
 * Drives FAlchemyPreloadingScreenBase / SAlchemyLoadingScreenWidget and FPreLoadScreenManager render window.
 */
USTRUCT(BlueprintType)
struct FAlchemyPreLoadingPhaseConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	FAlchemyWindowConfig WindowConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slate Styling")
	FString TextTheme = TEXT("Default");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slate Styling")
	FString WindowTheme = TEXT("Default");

	/** Relative path inside the mounted Theme .pak (e.g., "/Game/Theme/Textures/T_PreloadBg.T_PreloadBg") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slate Styling")
	FString BackgroundImagePath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slate Styling")
	FColor ProgressBarColor = FColor(0, 174, 239, 255);

	FAlchemyPreLoadingPhaseConfig()
	{
		WindowConfig.WindowTitle = TEXT("Alchemy - Initializing...");
		WindowConfig.Size = FIntPoint(600, 250);
		WindowConfig.bAlwaysOnTop = true;
		WindowConfig.bAllowResize = false;
		WindowConfig.bAllowMinimize = false;
		WindowConfig.bAllowMaximize = false;
		WindowConfig.bAllowClose = false;
	}
};

/**
 * Unique configuration for Phase 2: Loading (Widget-only; no level/camera transitions).
 * Applied via EngineLoadingScreen SWindow or GEngine->GameViewport->GetWindow() + CommonUI widget.
 */
USTRUCT(BlueprintType)
struct FAlchemyLoadingPhaseConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	FAlchemyWindowConfig WindowConfig;

	/** Widget displayed during Stage 2 while streaming the "Workflow" asset bundle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Widget", meta = (AssetBundles = "Preload"))
	TSoftClassPtr<UCommonActivatableWidget> LoadingWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Widget", meta = (AssetBundles = "Preload"))
	TSoftObjectPtr<UTexture2D> BackgroundTexture;

	FAlchemyLoadingPhaseConfig()
	{
		WindowConfig.WindowTitle = TEXT("Alchemy - Loading...");
		WindowConfig.Size = FIntPoint(800, 480);
		WindowConfig.bAlwaysOnTop = false;
		WindowConfig.bAllowResize = false;
		WindowConfig.bAllowMinimize = true;
		WindowConfig.bAllowMaximize = false;
		WindowConfig.bAllowClose = true;
	}
};

/** Defines behavior, level/camera routing, and UI for a single phase */
USTRUCT(BlueprintType)
struct FAlchemyPhaseDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phase")
	EAlchemyInstallPhase Phase = EAlchemyInstallPhase::Home;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	FAlchemyWindowConfig WindowConfig;

	/** False = unattended/auto-advancing; True = waits for user action */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phase")
	bool bIsInteractive = true;

	/** Leave null to stay in the current level (enables multi-phase single levels) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level & Camera", meta = (AssetBundles = "Workflow"))
	TSoftObjectPtr<UWorld> TargetLevel;

	/** Optional camera tag inside the active level to blend to when entering this phase */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level & Camera")
	FGameplayTag CameraAnchorTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level & Camera")
	float CameraBlendTime = 1.25f;

	/** Primary widget pushed onto the CommonUI stack for this phase */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Presentation", meta = (AssetBundles = "Workflow"))
	TSoftClassPtr<UCommonActivatableWidget> PhaseWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Presentation")
	EAlchemyPresentationMode PresentationMode = EAlchemyPresentationMode::StandardUI;

	/** Polymorphic presentation payload */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Presentation", meta = (
		BaseStruct = "/Script/Alchemy.AlchemyPresentationConfig",
		ExcludeBaseStruct,
		EditCondition = "PresentationMode != EAlchemyPresentationMode::StandardUI"
	))
	FInstancedStruct PresentationConfig;
};

/**
 * Lightweight configuration strictly for non-interactive boot phases (PreLoading & Loading).
 * Contains only display/widget options—no level loads or camera transitions.
 */
USTRUCT(BlueprintType)
struct ALCHEMY_API FAlchemyNonInteractivePhaseConfig
{
	GENERATED_BODY()

	/** Widget pushed to the root CommonUI stack during this boot phase (loaded in the Preload bundle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (AssetBundles = "Preload"))
	TSoftClassPtr<UCommonActivatableWidget> DisplayWidgetClass;

	/** Optional presentation style (e.g., SimpleProgress, VideoPlaylist, Slideshow) for the Loading phase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
	EAlchemyPresentationMode DisplayMode = EAlchemyPresentationMode::ProgressOnly;

	/** Display payload struct (e.g., FProgressDisplayConfig, FVideoPlaylistConfig, FSlideshowConfig). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (BaseStruct = "/Script/Alchemy.AlchemyPresentationPayloadBase", ExcludeBaseStruct, AssetBundles = "Preload"))
	FInstancedStruct DisplayPayload;

	/** Minimum duration (in seconds) to keep this screen visible to prevent jarring flashes on fast SSDs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display", meta = (ClampMin = "0.0"))
	float MinimumDisplayDuration = 0.5f;
};