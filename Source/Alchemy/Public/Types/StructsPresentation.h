#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "FileMediaSource.h"
#include "StructsPresentation.generated.h"


/** Base polymorphic struct for presentation-specific assets and settings */
USTRUCT(BlueprintType)
struct FPhasePresentationConfig
{
    GENERATED_BODY()
    virtual ~FPhasePresentationConfig() = default;
};

USTRUCT(BlueprintType)
struct FProgressWindowConfig : public FPhasePresentationConfig
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Preload,Workflow"))
    TSoftClassPtr<UCommonActivatableWidget> ProgressWidgetClass;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Preload,Workflow"))
    TSoftObjectPtr<UTexture2D> BackgroundImage;
};

USTRUCT(BlueprintType)
struct FVideoPlaylistConfig : public FPhasePresentationConfig
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Workflow"))
    TArray<TSoftObjectPtr<UFileMediaSource>> Videos;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bLoopPlaylist = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Preload,Workflow"))
    TSoftClassPtr<UCommonActivatableWidget> OverlayProgressWidget;
};

USTRUCT(BlueprintType)
struct FSlideshowConfig : public FPhasePresentationConfig
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Workflow"))
    TArray<TSoftObjectPtr<UTexture2D>> Slides;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float SecondsPerSlide = 6.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Preload,Workflow"))
    TSoftClassPtr<UCommonActivatableWidget> OverlayProgressWidget;
};

USTRUCT(BlueprintType)
struct FMiniGameConfig : public FPhasePresentationConfig
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Workflow"))
    TSoftObjectPtr<UWorld> MiniGameLevel;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Workflow"))
    TSoftClassPtr<UCommonActivatableWidget> MiniGameHUDWidget;
};

