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
	FString LauncherRelativeExecutable = TEXT("AlchemyLauncher.exe");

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