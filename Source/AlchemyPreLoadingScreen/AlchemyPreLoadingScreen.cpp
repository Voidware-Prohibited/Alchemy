// Fill out your copyright notice in the Description page of Project Settings.

#include "AlchemyPreLoadingScreen.h"
#include "SlateOptMacros.h"
#include "Widgets/SWindow.h"
#include "Modules/ModuleManager.h"
#include "Public/AlchemyPreLoadingScreenBase.h"
#include "PreLoadScreenManager.h"

#define LOCTEXT_NAMESPACE "FAlchemyPreLoadingScreen"

// TSharedRef<FAlchemyPreloadingScreenBase> MyPreLoadScreen;

void FAlchemyPreLoadingScreen::StartupModule()
{
    // Preload screens will never be displayed on a dedicated server or commandlet.
    if (IsRunningDedicatedServer() || IsRunningCommandlet() || GIsEditor)
    {
        return;
    }

    // There's also no point in doing anything while in the editor or in headless mode.
    if (GIsEditor || !FApp::CanEverRender() || !FPreLoadScreenManager::Get())
    {
        return;
    }

    if (FPreLoadScreenManager* PreLoadScreenManager = FPreLoadScreenManager::Get())
    {
        MyCustomPreloadScreen = MakeShared<FAlchemyPreloadingScreenBase>();
        MyCustomPreloadScreen->Init();
        PreLoadScreenManager->RegisterPreLoadScreen(MyCustomPreloadScreen);

        // TSharedPtr<FAlchemyPreloadingScreenBase> CustomPreLoadScreen = MakeShared<FAlchemyPreloadingScreenBase>();
        // FPreLoadScreenManager::Get()->RegisterPreLoadScreen(CustomPreLoadScreen);

        PreLoadScreenManager->OnPreLoadScreenManagerCleanUp.AddRaw(
            this, &FAlchemyPreLoadingScreen::OnPreLoadScreenManagerCleanUp);
    }
}

void FAlchemyPreLoadingScreen::OnPreLoadScreenManagerCleanUp()
{
    MyCustomPreloadScreen->CleanUp();
}

IMPLEMENT_MODULE(FAlchemyPreLoadingScreen, AlchemyPreLoadingScreen)
