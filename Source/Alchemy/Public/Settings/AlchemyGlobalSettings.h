// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AlchemyGlobalSettings.generated.h"

class FAlchemyPreloadingScreenBase;
/**
 * 
 */
UCLASS(Config = Alchemy, DefaultConfig)
class ALCHEMY_API UAlchemyGlobalSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UAlchemyGlobalSettings();
	
	UPROPERTY(Config, EditAnywhere, Category = "PreLoadingScreen")
	FVector2D WindowSize {600.0f, 250.0f};

	UPROPERTY(Config, EditAnywhere, Category = "PreLoadingScreen")
	bool bAllowMinimize {false};

	UPROPERTY(Config, EditAnywhere, Category = "PreLoadingScreen")
	bool bAlwaysOnTop {true};

#if WITH_EDITOR
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
	virtual FText GetSectionText() const override { return NSLOCTEXT("Alchemy", "AlchemySectionText", "Alchemy Settings"); }
	virtual FText GetSectionDescription() const override { return NSLOCTEXT("Alchemy", "AlchemySectionDesc", "Configure Alchemy Global Settings"); }
#endif
};
