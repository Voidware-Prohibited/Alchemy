#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"
#include "CommonActivatableWidget.h"
#include "EnumsCommon.h"
#include "EnumsPresentation.h"
#include "StructsPhase.generated.h"

/** Defines behavior, level/camera routing, and UI for a single phase */
USTRUCT(BlueprintType)
struct FAlchemyPhaseDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EAlchemyInstallPhase Phase = EAlchemyInstallPhase::Home;

	/** False = unattended/auto-advancing; True = waits for user action */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bIsInteractive = true;

	/** Leave null to stay in the current level (enables multi-phase single levels) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Workflow"))
	TSoftObjectPtr<UWorld> TargetLevel;

	/** Optional camera tag inside the active level to blend to when entering this phase */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag CameraAnchorTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CameraBlendTime = 1.25f;

	/** Primary widget pushed onto the CommonUI stack for this phase */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Workflow"))
	TSoftClassPtr<UCommonActivatableWidget> PhaseWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EAlchemyPresentationMode PresentationMode = EAlchemyPresentationMode::StandardUI;

	/** Polymorphic presentation payload */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (BaseStruct = "/Script/YourInstaller.PhasePresentationConfig", ExcludeBaseStruct))
	FInstancedStruct PresentationConfig;
};