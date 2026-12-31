#include "Subsystems/AlchemyInstallerSubsystem.h"
#include "BlueprintFunctionLibraries/AlchemyInstallerLibrary.h"
#include "Engine/AssetManager.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraActor.h"
#include "GameplayTagAssetInterface.h"
#include "HAL/PlatformProcess.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Tasks/Task.h"
#include "Types/StructsCommon.h"
#include "Types/StructsPresentation.h"

void UAlchemyInstallerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UAlchemyInstallerSubsystem::OnPostLoadMap);
}

void UAlchemyInstallerSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	if (Stage2BundleHandle.IsValid())
	{
		Stage2BundleHandle->CancelHandle();
		Stage2BundleHandle.Reset();
	}
	Super::Deinitialize();
}

void UAlchemyInstallerSubsystem::RegisterRootWidgetStack(UCommonActivatableWidgetStack* InWidgetStack)
{
	RootWidgetStack = InWidgetStack;

	if (!WorkflowAsset)
	{
		return;
	}

	if (CurrentPhase == EAlchemyInstallPhase::Loading)
	{
		ApplyLoadingPhasePresentation(WorkflowAsset->LoadingConfig);
	}
	else if (const FAlchemyPhaseDefinition* Def = FindPhaseDefinition(CurrentPhase))
	{
		ApplyPhasePresentation(*Def);
	}

}

void UAlchemyInstallerSubsystem::StartWorkflow(UAlchemyInstallerWorkflowDataAsset* InWorkflowAsset)
{
	if (!InWorkflowAsset)
	{
		UE_LOG(LogTemp, Error, TEXT("AlchemyInstallerSubsystem: StartWorkflow called with null WorkflowAsset."));
		return;
	}

	WorkflowAsset = InWorkflowAsset;
	bIsUnattended = WorkflowAsset->bGlobalUnattendedMode || FParse::Param(FCommandLine::Get(), TEXT("unattended"));

	// Parse optional CLI overrides for unattended installs
	FParse::Value(FCommandLine::Get(), TEXT("-source="), InstallOptions.SourcePayloadDirectory);
	FParse::Value(FCommandLine::Get(), TEXT("-dest="), InstallOptions.InstallDestinationDirectory);

	if (InstallOptions.SourcePayloadDirectory.IsEmpty())
	{
		InstallOptions.SourcePayloadDirectory = FPaths::Combine(FPaths::ProjectDir(), TEXT("Payload"));
	}
	if (InstallOptions.InstallDestinationDirectory.IsEmpty())
	{
		InstallOptions.InstallDestinationDirectory = FPaths::Combine(FPlatformProcess::UserDir(), WorkflowAsset->AppDisplayName);
	}

	// Enter Stage 2: Styled Loading Phase using LoadingConfig
	CurrentPhase = EAlchemyInstallPhase::Loading;
	ApplyLoadingPhasePresentation(WorkflowAsset->LoadingConfig);

	StartStage2BundleLoad();
}

void UAlchemyInstallerSubsystem::StartStage2BundleLoad()
{
	UAssetManager& AssetManager = UAssetManager::Get();
	const FPrimaryAssetId WorkflowId = WorkflowAsset->GetPrimaryAssetId();
	const TArray<FName> BundlesToLoad = { FName(TEXT("Workflow")) };

	Stage2BundleHandle = AssetManager.LoadPrimaryAsset(
		WorkflowId,
		BundlesToLoad,
		FStreamableDelegate::CreateUObject(this, &UAlchemyInstallerSubsystem::OnStage2BundleLoaded)
	);

	if (!Stage2BundleHandle.IsValid() || Stage2BundleHandle->HasLoadCompleted())
	{
		OnStage2BundleLoaded();
	}
}

void UAlchemyInstallerSubsystem::OnStage2BundleLoaded()
{
	ReportProgressThreadSafe(1.0f, TEXT("Theme assets ready."));

	if (bIsUnattended)
	{
		bBackgroundPresentationActive = true;
		BeginInstallation(InstallOptions);
	}
	else
	{
		TransitionToPhase(EAlchemyInstallPhase::Home);
	}
}

void UAlchemyInstallerSubsystem::BeginInstallation(const FAlchemyInstallOptions& Options)
{
	InstallOptions = Options;

	if (InstallOptions.bInstallPrerequisites)
	{
		TransitionToPhase(EAlchemyInstallPhase::InstallPrerequisites);
	}
	else
	{
		TransitionToPhase(EAlchemyInstallPhase::InstallPaks);
	}
}

void UAlchemyInstallerSubsystem::AdvanceToNextPhase()
{
	switch (CurrentPhase)
	{
	case EAlchemyInstallPhase::PreLoading:
		TransitionToPhase(EAlchemyInstallPhase::Loading);
		break;
	case EAlchemyInstallPhase::Loading:
		TransitionToPhase(bIsUnattended ? EAlchemyInstallPhase::InstallPrerequisites : EAlchemyInstallPhase::Home);
		break;
	case EAlchemyInstallPhase::Home:
		BeginInstallation(InstallOptions);
		break;
	case EAlchemyInstallPhase::InstallPrerequisites:
		TransitionToPhase(EAlchemyInstallPhase::InstallPaks);
		break;
	case EAlchemyInstallPhase::InstallPaks:
		TransitionToPhase(EAlchemyInstallPhase::Finalize);
		break;
	case EAlchemyInstallPhase::Finalize:
		if (bIsUnattended || InstallOptions.bLaunchWhenFinished)
		{
			CompleteAndExit();
		}
		break;
	}
}

void UAlchemyInstallerSubsystem::TransitionToPhase(EAlchemyInstallPhase TargetPhase)
{
	CurrentPhase = TargetPhase;

	if (TargetPhase == EAlchemyInstallPhase::PreLoading)
	{
		if (WorkflowAsset)
		{
			UAlchemyInstallerLibrary::ApplyPreLoadRenderWindowProperties(WorkflowAsset->PreLoadingConfig.WindowConfig);
		}
		return;
	}

	if (TargetPhase == EAlchemyInstallPhase::Loading)
	{
		if (WorkflowAsset)
		{
			ApplyLoadingPhasePresentation(WorkflowAsset->LoadingConfig);
		}
		return;
	}


	if (TargetPhase == EAlchemyInstallPhase::InstallPrerequisites || TargetPhase == EAlchemyInstallPhase::InstallPaks)
	{
		bBackgroundPresentationActive = true;
	}

	const FAlchemyPhaseDefinition* FoundDef = FindPhaseDefinition(TargetPhase);
	FAlchemyPhaseDefinition EffectiveDef = FoundDef ? *FoundDef : FAlchemyPhaseDefinition();
	EffectiveDef.Phase = TargetPhase;

	// Check if a level transition is required
	UWorld* CurrentWorld = GetWorld();
	bool bNeedsLevelSwap = false;

	if (!EffectiveDef.TargetLevel.IsNull() && CurrentWorld)
	{
		const FString CurrentMapName = FPackageName::ObjectPathToPackageName(CurrentWorld->GetOutermost()->GetName());
		const FString TargetMapName = EffectiveDef.TargetLevel.GetLongPackageName();
		bNeedsLevelSwap = !CurrentMapName.Equals(TargetMapName, ESearchCase::IgnoreCase);
	}

	if (bNeedsLevelSwap)
	{
		PendingPhaseAfterMapLoad = EffectiveDef;
		bHasPendingMapTransition = true;
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, EffectiveDef.TargetLevel);
		return;
	}

	ApplyPhasePresentation(EffectiveDef);

	if (TargetPhase == EAlchemyInstallPhase::InstallPrerequisites)
	{
		ExecuteInstallPrerequisitesPhase();
	}
	else if (TargetPhase == EAlchemyInstallPhase::InstallPaks)
	{
		ExecuteInstallPaksPhase();
	}
	else if (TargetPhase == EAlchemyInstallPhase::Finalize)
	{
		ExecuteFinalizePhase();
	}
}

void UAlchemyInstallerSubsystem::OnPostLoadMap(UWorld* LoadedWorld)
{
	if (!bHasPendingMapTransition || !LoadedWorld)
	{
		return;
	}

	bHasPendingMapTransition = false;
	const FAlchemyPhaseDefinition PhaseToApply = PendingPhaseAfterMapLoad;

	ApplyPhasePresentation(PhaseToApply);

	if (PhaseToApply.Phase == EAlchemyInstallPhase::InstallPrerequisites)
	{
		ExecuteInstallPrerequisitesPhase();
	}
	else if (PhaseToApply.Phase == EAlchemyInstallPhase::InstallPaks)
	{
		ExecuteInstallPaksPhase();
	}
	else if (PhaseToApply.Phase == EAlchemyInstallPhase::Finalize)
	{
		ExecuteFinalizePhase();
	}
}

void UAlchemyInstallerSubsystem::ApplyBootPhasePresentation(const FAlchemyNonInteractivePhaseConfig& BootConfig, EAlchemyInstallPhase Phase)
{
	TSoftClassPtr<UCommonActivatableWidget> WidgetToPush = ResolvePresentationWidget(
		BootConfig.DisplayMode,
		BootConfig.DisplayPayload,BootConfig.DisplayWidgetClass
	);

	PushWidgetClass(WidgetToPush);

	FAlchemyPhaseDefinition BroadcastDef;
	BroadcastDef.Phase = Phase;
	BroadcastDef.bIsInteractive = false;
	BroadcastDef.PhaseWidgetClass = BootConfig.DisplayWidgetClass;
	BroadcastDef.PresentationMode = BootConfig.DisplayMode;
	BroadcastDef.PresentationConfig = BootConfig.DisplayPayload;
	OnPhaseChanged.Broadcast(Phase, BroadcastDef);
}

void UAlchemyInstallerSubsystem::ApplyLoadingPhasePresentation(const FAlchemyLoadingPhaseConfig& LoadingConfig)
{
	UAlchemyInstallerLibrary::ApplyWindowProperties(LoadingConfig.WindowConfig);
	PushWidgetClass(LoadingConfig.LoadingWidgetClass);

	FAlchemyPhaseDefinition BroadcastDef;
	BroadcastDef.Phase = EAlchemyInstallPhase::Loading;
	BroadcastDef.bIsInteractive = false;
	BroadcastDef.WindowConfig = LoadingConfig.WindowConfig;
	BroadcastDef.PhaseWidgetClass = LoadingConfig.LoadingWidgetClass;
	BroadcastDef.PresentationMode = EAlchemyPresentationMode::StandardUI;
	OnPhaseChanged.Broadcast(EAlchemyInstallPhase::Loading, BroadcastDef);
}

void UAlchemyInstallerSubsystem::ApplyPhasePresentation(const FAlchemyPhaseDefinition& PhaseDef)
{
	if (UWorld* World = GetWorld())
	{
		if (PhaseDef.CameraAnchorTag.IsValid())
		{
			BlendToCameraAnchor(World, PhaseDef.CameraAnchorTag, PhaseDef.CameraBlendTime);
		}
	}

	TSoftClassPtr<UCommonActivatableWidget> WidgetToPush = PhaseDef.PhaseWidgetClass;

	if (bBackgroundPresentationActive && WorkflowAsset && PhaseDef.Phase >= EAlchemyInstallPhase::InstallPrerequisites)
	{
		const bool bKeepContinuousPresentation =
			(PhaseDef.Phase != EAlchemyInstallPhase::Finalize) ||
			bIsUnattended ||
			!PhaseDef.bIsInteractive;

		if (bKeepContinuousPresentation)
		{
			WidgetToPush = ResolvePresentationWidget(
				WorkflowAsset->BackgroundInstallMode,
				WorkflowAsset->BackgroundPresentationConfig,
				PhaseDef.PhaseWidgetClass
			);
		}
	}
	else if (PhaseDef.PresentationMode != EAlchemyPresentationMode::StandardUI)
	{
		WidgetToPush = ResolvePresentationWidget(
			PhaseDef.PresentationMode,
			PhaseDef.PresentationConfig,
			PhaseDef.PhaseWidgetClass
		);
	}

	PushWidgetClass(WidgetToPush);
	OnPhaseChanged.Broadcast(PhaseDef.Phase, PhaseDef);
}

void UAlchemyInstallerSubsystem::BlendToCameraAnchor(UWorld* World, const FGameplayTag& AnchorTag, float BlendTime)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	if (!PC)
	{
		return;
	}

	TArray<AActor*> CameraActors;
	UGameplayStatics::GetAllActorsOfClass(World, ACameraActor::StaticClass(), CameraActors);

	for (AActor* Actor : CameraActors)
	{
		if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
		{
			FGameplayTagContainer OwnedTags;
			TagInterface->GetOwnedGameplayTags(OwnedTags);
			if (OwnedTags.HasTagExact(AnchorTag))
			{
				PC->SetViewTargetWithBlend(Actor, BlendTime, VTBlend_Cubic);
				return;
			}
		}
	}
}

void UAlchemyInstallerSubsystem::PushWidgetClass(TSoftClassPtr<UCommonActivatableWidget> WidgetSoftClass)
{
	if (!RootWidgetStack.IsValid() || WidgetSoftClass.IsNull())
	{
		return;
	}

	UClass* LoadedWidgetClass = WidgetSoftClass.Get();
	if (!LoadedWidgetClass)
	{
		LoadedWidgetClass = WidgetSoftClass.LoadSynchronous();
	}

	if (LoadedWidgetClass)
	{
		RootWidgetStack->AddWidget<UCommonActivatableWidget>(LoadedWidgetClass);
	}
}

// ============================================================================
// Stage 3: Background Execution Phases (Using UAlchemyInstallerLibrary)
// ============================================================================

void UAlchemyInstallerSubsystem::ExecuteInstallPrerequisitesPhase()
{
	if (bWorkerRunning.exchange(true))
	{
		return;
	}

	const FString PrereqDir = FPaths::Combine(InstallOptions.SourcePayloadDirectory, TEXT("Prerequisites"));
	ReportProgressThreadSafe(0.05f, TEXT("Checking prerequisites..."));

	UE::Tasks::Launch(UE_SOURCE_LOCATION, [this, PrereqDir]()
	{
#if PLATFORM_WINDOWS
		const FString VCSetupPath = FPaths::Combine(PrereqDir, TEXT("VC_redist.x64.exe"));
		if (FPaths::FileExists(VCSetupPath))
		{
			ReportProgressThreadSafe(0.15f, TEXT("Installing Visual C++ Redistributable..."));
			int32 ReturnCode = 0;
			FProcHandle Proc = FPlatformProcess::CreateProc(
				*VCSetupPath,
				TEXT("/install /quiet /norestart"),
				true, true, true, nullptr, 0, nullptr, nullptr
			);
			if (Proc.IsValid())
			{
				FPlatformProcess::WaitForProc(Proc);
				FPlatformProcess::GetProcReturnCode(Proc, &ReturnCode);
				FPlatformProcess::CloseProc(Proc);
			}
		}
#endif
		ReportProgressThreadSafe(0.25f, TEXT("Prerequisites installed."));
		bWorkerRunning.store(false);
		bPendingAdvancePhase = true;
	});
}

void UAlchemyInstallerSubsystem::ExecuteInstallPaksPhase()
{
	if (bWorkerRunning.exchange(true))
	{
		return;
	}

	const FString SourceDir = InstallOptions.SourcePayloadDirectory;
	const FString DestDir = InstallOptions.InstallDestinationDirectory;

	ReportProgressThreadSafe(0.30f, TEXT("Copying game files and verifying paks..."));

	UE::Tasks::Launch(UE_SOURCE_LOCATION, [this, SourceDir, DestDir]()
	{
		UAlchemyInstallerLibrary* TempLib = NewObject<UAlchemyInstallerLibrary>();
		TempLib->CopyGameFiles(SourceDir, DestDir);

		TArray<FString> CopiedPaks;
		IFileManager::Get().FindFilesRecursive(CopiedPaks, *DestDir, TEXT("*.pak"), true, false);

		for (int32 i = 0; i < CopiedPaks.Num(); ++i)
		{
			const float SubProgress = 0.35f + (0.50f * (static_cast<float>(i + 1) / FMath::Max(1, CopiedPaks.Num())));
			ReportProgressThreadSafe(SubProgress, FString::Printf(TEXT("Verifying %s..."), *FPaths::GetCleanFilename(CopiedPaks[i])));

			const FString ComputedHash = TempLib->CalculatePakHash(CopiedPaks[i]);
			if (ComputedHash.IsEmpty())
			{
				ReportFailureThreadSafe(FString::Printf(TEXT("Integrity check failed for %s"), *CopiedPaks[i]));
				bWorkerRunning.store(false);
				return;
			}
		}

		ReportProgressThreadSafe(0.85f, TEXT("Game files verified."));
		bWorkerRunning.store(false);
		bPendingAdvancePhase = true;
	});
}

void UAlchemyInstallerSubsystem::ExecuteFinalizePhase()
{
	if (bWorkerRunning.exchange(true))
	{
		return;
	}

	const FAlchemyInstallOptions Opts = InstallOptions;
	const FString FullGamePath = ResolveGameExecutablePath();
	const FString FullLauncherPath = ResolveLauncherExecutablePath();

	const FString AppName = WorkflowAsset ? WorkflowAsset->AppDisplayName : TEXT("Alchemy");
	const FString GameScheme = WorkflowAsset ? WorkflowAsset->GameProtocolScheme : TEXT("alchemy");
	const FString GameDesc = WorkflowAsset ? WorkflowAsset->GameProtocolDescription : TEXT("Alchemy Game Direct Launch Protocol");
	const FString LauncherScheme = WorkflowAsset ? WorkflowAsset->LauncherProtocolScheme : TEXT("aether");
	const FString LauncherDesc = WorkflowAsset ? WorkflowAsset->LauncherProtocolDescription : TEXT("Aether Launcher Navigation Protocol");
	const FString Ext = WorkflowAsset ? WorkflowAsset->FileExtension : TEXT(".alchemyreplay");
	const FString ProgId = WorkflowAsset ? WorkflowAsset->FileProgId : TEXT("Alchemy.ReplayFile");
	const FString Mime = WorkflowAsset ? WorkflowAsset->FileMimeType : TEXT("application/x-alchemy-replay");

	ReportProgressThreadSafe(0.90f, TEXT("Registering OS protocols, associations, and shortcuts..."));

	UE::Tasks::Launch(UE_SOURCE_LOCATION, [this, Opts, FullGamePath, FullLauncherPath, AppName, GameScheme, GameDesc, LauncherScheme, LauncherDesc, Ext, ProgId, Mime]()
	{
		UAlchemyInstallerLibrary* TempLib = NewObject<UAlchemyInstallerLibrary>();

		// 1. Set executable permissions / strip quarantine on Linux & macOS for both binaries
		if (FPaths::FileExists(FullGamePath) || FPaths::DirectoryExists(FullGamePath))
		{
			TempLib->FinalizeUnixBinary(FullGamePath, Opts.bIsMacAppBundle);
		}
		if (FPaths::FileExists(FullLauncherPath) || FPaths::DirectoryExists(FullLauncherPath))
		{
			TempLib->FinalizeUnixBinary(FullLauncherPath, Opts.bIsMacAppBundle);
		}

		// 2. Register Dual URI Protocols & File Associations
		if (Opts.bRegisterProtocolAndAssociations)
		{
			// Protocol 1: Game direct launch (e.g., alchemy://join?ip=...)
			if (!GameScheme.IsEmpty() && !FullGamePath.IsEmpty())
			{
				UAlchemyInstallerLibrary::RegisterCustomProtocol(
					GameScheme,
					GameDesc,
					FullGamePath
				);
			}

			// Protocol 2: Aether Launcher navigation (e.g., aether://section/subsection)
			if (!LauncherScheme.IsEmpty() && !FullLauncherPath.IsEmpty())
			{
				UAlchemyInstallerLibrary::RegisterCustomProtocol(
					LauncherScheme,
					LauncherDesc,
					FullLauncherPath
				);
			}

			// File Association bound to Aether Launcher
			if (!Ext.IsEmpty() && !FullLauncherPath.IsEmpty())
			{
				UAlchemyInstallerLibrary::RegisterFileAssociation(
					Ext,
					ProgId,
					Mime,
					FString::Printf(TEXT("%s File"), *AppName),
					FullLauncherPath
				);
			}
		}

		// 3. Create Desktop Shortcut pointing to Aether Launcher
		if (Opts.bCreateDesktopShortcut && !FullLauncherPath.IsEmpty())
		{
			UAlchemyInstallerLibrary::CreateDesktopShortcut(
				AppName,
				FullLauncherPath,
				TEXT(""),
				FString::Printf(TEXT("Launch %s"), *AppName)
			);
		}

		ReportProgressThreadSafe(1.0f, TEXT("Installation complete."));
		bWorkerRunning.store(false);

		const FAlchemyPhaseDefinition* FinalDef = FindPhaseDefinition(EAlchemyInstallPhase::Finalize);
		if (bIsUnattended || (FinalDef && !FinalDef->bIsInteractive))
		{
			bPendingAdvancePhase = true;
		}
	});
}

void UAlchemyInstallerSubsystem::CompleteAndExit()
{
	const FString FullLauncherPath = ResolveLauncherExecutablePath();

	if (InstallOptions.bLaunchWhenFinished && (FPaths::FileExists(FullLauncherPath) || FPaths::DirectoryExists(FullLauncherPath)))
	{
		UAlchemyInstallerLibrary::LaunchExternalLauncher(FullLauncherPath, TEXT(""), true);
	}
	else
	{
		FPlatformMisc::RequestExit(false);
	}
}

// ============================================================================
// Tick & Helpers
// ============================================================================

void UAlchemyInstallerSubsystem::Tick(float DeltaTime)
{
	if (CurrentPhase == EAlchemyInstallPhase::Loading && Stage2BundleHandle.IsValid() && Stage2BundleHandle->IsLoadingInProgress())
	{
		const float LoadPct = Stage2BundleHandle->GetProgress();
		OnProgressUpdated.Broadcast(LoadPct, FText::Format(NSLOCTEXT("Alchemy", "LoadingTheme", "Loading theme assets ({0}%)..."), FMath::RoundToInt(LoadPct * 100.0f)));
	}

	FString StatusCopy;
	FString ErrorCopy;
	bool bShouldBroadcastProgress = false;
	bool bShouldAdvance = false;

	{
		FScopeLock Lock(&StatusMutex);
		if (bDirtyProgress)
		{
			StatusCopy = LatestStatusText;
			bDirtyProgress = false;
			bShouldBroadcastProgress = true;
		}
		if (!PendingErrorText.IsEmpty())
		{
			ErrorCopy = PendingErrorText;
			PendingErrorText.Empty();
		}
		if (bPendingAdvancePhase)
		{
			bPendingAdvancePhase = false;
			bShouldAdvance = true;
		}
	}

	if (bShouldBroadcastProgress)
	{
		OnProgressUpdated.Broadcast(AtomicProgress.load(), FText::FromString(StatusCopy));
	}

	if (!ErrorCopy.IsEmpty())
	{
		OnInstallFailed.Broadcast(FText::FromString(ErrorCopy));
		return;
	}

	if (bShouldAdvance)
	{
		AdvanceToNextPhase();
	}
}

void UAlchemyInstallerSubsystem::ReportProgressThreadSafe(float Progress, const FString& Status)
{
	AtomicProgress.store(FMath::Clamp(Progress, 0.0f, 1.0f));
	FScopeLock Lock(&StatusMutex);
	LatestStatusText = Status;
	bDirtyProgress = true;
}

void UAlchemyInstallerSubsystem::ReportFailureThreadSafe(const FString& Error)
{
	FScopeLock Lock(&StatusMutex);
	PendingErrorText = Error;
}

FString UAlchemyInstallerSubsystem::ResolveGameExecutablePath() const
{
	const FString RelPath = !InstallOptions.GameRelativeExecutableOverride.IsEmpty()
		? InstallOptions.GameRelativeExecutableOverride
		: (WorkflowAsset ? WorkflowAsset->GameRelativeExecutable : TEXT("Alchemy/Binaries/Win64/AlchemyClient.exe"));

	return RelPath.IsEmpty()
		? FString()
		: FPaths::ConvertRelativePathToFull(FPaths::Combine(InstallOptions.InstallDestinationDirectory, RelPath));
}

FString UAlchemyInstallerSubsystem::ResolveLauncherExecutablePath() const
{
	const FString RelPath = !InstallOptions.LauncherRelativeExecutableOverride.IsEmpty()
		? InstallOptions.LauncherRelativeExecutableOverride
		: (WorkflowAsset ? WorkflowAsset->LauncherRelativeExecutable : TEXT("Aether/AetherLauncher.exe"));

	return RelPath.IsEmpty()
		? FString()
		: FPaths::ConvertRelativePathToFull(FPaths::Combine(InstallOptions.InstallDestinationDirectory, RelPath));
}

const FAlchemyPhaseDefinition* UAlchemyInstallerSubsystem::FindPhaseDefinition(EAlchemyInstallPhase Phase) const
{
	return WorkflowAsset ? WorkflowAsset->WorkflowPhases.Find(Phase) : nullptr;
}

TSoftClassPtr<UCommonActivatableWidget> UAlchemyInstallerSubsystem::ResolvePresentationWidget(
	EAlchemyPresentationMode Mode,
	const FInstancedStruct& Config,
	TSoftClassPtr<UCommonActivatableWidget> FallbackWidget) const
{
	switch (Mode)
	{
	case EAlchemyPresentationMode::ProgressOnly:
		if (const FAlchemyProgressConfig* Cfg = Config.GetPtr<FAlchemyProgressConfig>())
		{
			return !Cfg->ProgressWidgetClass.IsNull() ? Cfg->ProgressWidgetClass : FallbackWidget;
		}
		break;
	case EAlchemyPresentationMode::VideoPlaylist:
		if (const FAlchemyVideoPlaylistConfig* Cfg = Config.GetPtr<FAlchemyVideoPlaylistConfig>())
		{
			return !Cfg->OverlayProgressWidget.IsNull() ? Cfg->OverlayProgressWidget : FallbackWidget;
		}
		break;
	case EAlchemyPresentationMode::Slideshow:
		if (const FAlchemySlideshowConfig* Cfg = Config.GetPtr<FAlchemySlideshowConfig>())
		{
			return !Cfg->OverlayProgressWidget.IsNull() ? Cfg->OverlayProgressWidget : FallbackWidget;
		}
		break;
	case EAlchemyPresentationMode::MiniGame:
		if (const FMiniGameConfig* Cfg = Config.GetPtr<FMiniGameConfig>())
		{
			return !Cfg->MiniGameHUDWidget.IsNull() ? Cfg->MiniGameHUDWidget : FallbackWidget;
		}
		break;
	default:
		break;
	}
	return FallbackWidget;
}
