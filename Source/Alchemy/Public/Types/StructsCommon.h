#pragma once

#include "CoreMinimal.h"
#include "StructsCommon.generated.h"

USTRUCT(BlueprintType)
struct FAlchemyInstallOptions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SourcePayloadDirectory;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString InstallDestinationDirectory;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString GameRelativeExecutableOverride;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString LauncherRelativeExecutableOverride;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bIsMacAppBundle = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bInstallPrerequisites = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bCreateDesktopShortcut = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bRegisterProtocolAndAssociations = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bLaunchWhenFinished = true;
};

USTRUCT(BlueprintType)
struct FAlchemyWindowConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	FString WindowTitle = TEXT("Alchemy Installer");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	FIntPoint Size = FIntPoint(1024, 640);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	bool bCenterOnScreen = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	bool bAlwaysOnTop = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	bool bAllowResize = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	bool bAllowMinimize = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	bool bAllowMaximize = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	bool bAllowClose = true;
};