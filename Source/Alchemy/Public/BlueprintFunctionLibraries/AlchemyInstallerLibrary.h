// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AlchemyInstallerLibrary.generated.h"

/**
 * 
 */
UCLASS()
class ALCHEMY_API UAlchemyInstallerLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable)
	void CopyGameFiles(FString Source, FString Destination);
	
	UFUNCTION(BlueprintCallable)
	FString CalculatePakHash(FString FilePath);
	
};
