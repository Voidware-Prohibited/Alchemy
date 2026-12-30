// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "AlchemyPreLoadingScreenBase.h"
#include "PreLoadScreenManager.h"


class FAlchemyPreLoadingScreen : public IModuleInterface
{
public:
	virtual void StartupModule() override;

private:
	TSharedPtr<FAlchemyPreloadingScreenBase> MyCustomPreloadScreen;
	void OnPreLoadScreenManagerCleanUp();
	
	bool MountThemePakEarly(const FString& PakPath, int32 PakOrder);
};

