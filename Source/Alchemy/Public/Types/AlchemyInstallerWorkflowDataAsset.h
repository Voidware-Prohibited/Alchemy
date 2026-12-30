// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "StructsPhase.h"
#include "Engine/DataAsset.h"
#include "AlchemyInstallerWorkflowDataAsset.generated.h"

/**
 * 
 */
UCLASS()
class ALCHEMY_API UAlchemyInstallerWorkflowDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
	
	public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	bool bDefaultUnattended = false;

	/** Stage 1 (Preload) assets so Loading screen renders styled immediately */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Preload Styling", meta = (AssetBundles = "Preload"))
	TSoftClassPtr<UCommonActivatableWidget> LoadingPhaseWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Preload Styling", meta = (AssetBundles = "Preload"))
	TSoftObjectPtr<UTexture2D> LoadingBackgroundTexture;

	/** Ordered workflow phases */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Workflow", meta = (TitleProperty = "Phase"))
	TArray<FAlchemyPhaseDefinition> Phases;

	/** Presentation used from InstallPrereqs -> Finalize (or Loading -> Finalize if unattended) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Background Presentation")
	EAlchemyPresentationMode BackgroundInstallMode = EAlchemyPresentationMode::ProgressOnly;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Background Presentation", meta = (BaseStruct = "/Script/Alchemy.AlchemyPresentationConfig", ExcludeBaseStruct))
	FInstancedStruct BackgroundPresentationConfig;

	/** Metadata used during Finalize phase via UAlchemyInstallerLibrary */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Platform Integration")
	FString AppDisplayName = TEXT("Alchemy");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Platform Integration")
	FString ProtocolScheme = TEXT("alchemy");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Platform Integration")
	FString FileExtension = TEXT(".alchemyreplay");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Platform Integration")
	FString FileProgId = TEXT("Alchemy.ReplayFile");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Platform Integration")
	FString FileMimeType = TEXT("application/x-alchemy-replay");

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("InstallerWorkflow"), GetFName());
	}
};
