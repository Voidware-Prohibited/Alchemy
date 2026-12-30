// Fill out your copyright notice in the Description page of Project Settings.

#include "AlchemyPreLoadingScreen.h"
#include "SlateOptMacros.h"
#include "Widgets/SWindow.h"
#include "Modules/ModuleManager.h"
#include "Public/AlchemyPreLoadingScreenBase.h"
#include "PreLoadScreenManager.h"
#include "IPlatformFilePak.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/PackageName.h"
#include "Misc/ConfigCacheIni.h"
#include "AssetRegistry/AssetRegistryModule.h"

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
    
    // 1. Read CLI config or direct -ThemePak= flag
    TArray<FString> ThemePaks;
    FString ConfigPath, DirectThemePak;

    if (FParse::Value(FCommandLine::Get(), TEXT("InstallConfig="), ConfigPath) && FPaths::FileExists(ConfigPath))
    {
        FConfigFile CustomConfig;
        CustomConfig.Read(ConfigPath);
        CustomConfig.GetArray(TEXT("Installer"), TEXT("ThemePaks"), ThemePaks);
    }
    if (FParse::Value(FCommandLine::Get(), TEXT("ThemePak="), DirectThemePak))
    {
        ThemePaks.Add(DirectThemePak);
    }

    // 2. Mount theme paks with ascending PakOrder priority
    for (int32 i = 0; i < ThemePaks.Num(); ++i)
    {
        MountThemePakEarly(ThemePaks[i], 100 + i);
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

bool FAlchemyPreLoadingScreen::MountThemePakEarly(const FString& PakPath, int32 PakOrder)
{
    if (!FPaths::FileExists(PakPath))
    {
        return false;
    }

    IPlatformFile& InnerPlatform = FPlatformFileManager::Get().GetPlatformFile();
    FPakPlatformFile* PakPlatform = static_cast<FPakPlatformFile*>(
        FPlatformFileManager::Get().FindPlatformFile(FPakPlatformFile::GetTypeName())
    );

    if (!PakPlatform)
    {
        PakPlatform = new FPakPlatformFile();
        if (!PakPlatform->Initialize(&InnerPlatform, TEXT("")))
        {
            return false;
        }
        FPlatformFileManager::Get().SetPlatformFile(*PakPlatform);
    }

    const FString MountPoint = FPaths::ProjectContentDir();
    if (!PakPlatform->Mount(*PakPath, PakOrder, *MountPoint))
    {
        return false;
    }

    FPackageName::RegisterMountPoint(TEXT("/Game/"), MountPoint);
    return true;
}

void FAlchemyPreLoadingScreen::OnPreLoadScreenManagerCleanUp()
{
    MyCustomPreloadScreen->CleanUp();
}


IMPLEMENT_MODULE(FAlchemyPreLoadingScreen, AlchemyPreLoadingScreen)
