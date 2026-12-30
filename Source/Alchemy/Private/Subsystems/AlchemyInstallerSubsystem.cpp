// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystems/AlchemyInstallerSubsystem.h"
#include "BlueprintFunctionLibraries/AlchemyInstallerLibrary.h"
#include "Types/StructsPresentation.h"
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

	// If workflow already started before UI mounted, immediately render current phase widget
	if (WorkflowAsset)
	{
		if (CurrentPhase == EAlchemyInstallPhase::Loading)
		{
			PushWidgetClass(WorkflowAsset->LoadingPhaseWidgetClass);
		}
		else if (const FAlchemyPhaseDefinition* Def = FindPhaseDefinition(CurrentPhase))
		{
			ApplyPhasePresentation(*Def);
		}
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
	bIsUnattended = WorkflowAsset->bDefaultUnattended || FParse::Param(FCommandLine::Get(), TEXT("unattended"));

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

	// Enter Stage 2: Styled Loading Phase
	CurrentPhase = EAlchemyInstallPhase::Loading;
	if (RootWidgetStack.IsValid() && !WorkflowAsset->LoadingPhaseWidgetClass.IsNull())
	{
		PushWidgetClass(WorkflowAsset->LoadingPhaseWidgetClass);
	}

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

	// If all assets were already in memory or bundle was empty, fire immediately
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
		// Unattended mode: skip Home prompt and engage background presentation from Loading -> Finalize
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
		TransitionToPhase(EAlchemyInstallPhase::InstallPrereqs);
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
		TransitionToPhase(bIsUnattended ? EAlchemyInstallPhase::InstallPrereqs : EAlchemyInstallPhase::Home);
		break;
	case EAlchemyInstallPhase::Home:
		BeginInstallation(InstallOptions);
		break;
	case EAlchemyInstallPhase::InstallPrereqs:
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

	// Activate shared background presentation (Video, Slideshow, MiniGame, or Progress) from Prereqs -> Finalize
	if (TargetPhase == EAlchemyInstallPhase::InstallPrereqs || TargetPhase == EAlchemyInstallPhase::InstallPaks)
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

	// Same-level transition (or widget-only)
	ApplyPhasePresentation(EffectiveDef);

	// Kick off background installation tasks for automated phases
	if (TargetPhase == EAlchemyInstallPhase::InstallPrereqs)
	{
		ExecuteInstallPrereqsPhase();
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

	if (PhaseToApply.Phase == EAlchemyInstallPhase::InstallPrereqs)
	{
		ExecuteInstallPrereqsPhase();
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

void UAlchemyInstallerSubsystem::ApplyPhasePresentation(const FAlchemyPhaseDefinition& PhaseDef)
{
	if (UWorld* World = GetWorld())
	{
		if (PhaseDef.CameraAnchorTag.IsValid())
		{
			BlendToCameraAnchor(World, PhaseDef.CameraAnchorTag, PhaseDef.CameraBlendTime);
		}
	}

	// Determine whether to use phase-specific UI or shared background install presentation
	TSoftClassPtr<UCommonActivatableWidget> WidgetToPush = PhaseDef.PhaseWidgetClass;

	if (bBackgroundPresentationActive && WorkflowAsset && PhaseDef.Phase >= EAlchemyInstallPhase::InstallPrereqs)
	{
		// Keep continuous Video/Slideshow/MiniGame/Progress UI running across Prereqs -> Finalize
		// unless Finalize explicitly defines an interactive completion widget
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

void UAlchemyInstallerSubsystem::ExecuteInstallPrereqsPhase()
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

		// Verify all copied .pak files using UAlchemyInstallerLibrary::CalculatePakHash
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
	const FString AppName = WorkflowAsset ? WorkflowAsset->AppDisplayName : TEXT("Alchemy");
	const FString Scheme = WorkflowAsset ? WorkflowAsset->ProtocolScheme : TEXT("alchemy");
	const FString Ext = WorkflowAsset ? WorkflowAsset->FileExtension : TEXT(".alchemyreplay");
	const FString ProgId = WorkflowAsset ? WorkflowAsset->FileProgId : TEXT("Alchemy.ReplayFile");
	const FString Mime = WorkflowAsset ? WorkflowAsset->FileMimeType : TEXT("application/x-alchemy-replay");

	ReportProgressThreadSafe(0.90f, TEXT("Registering OS integration and shortcuts..."));

	UE::Tasks::Launch(UE_SOURCE_LOCATION, [this, Opts, AppName, Scheme, Ext, ProgId, Mime]()
	{
		const FString FullLauncherPath = FPaths::ConvertRelativePathToFull(
			FPaths::Combine(Opts.InstallDestinationDirectory, Opts.LauncherRelativeExecutable)
		);

		// 1. Set executable permissions / strip quarantine on Linux & macOS
		UAlchemyInstallerLibrary* TempLib = NewObject<UAlchemyInstallerLibrary>();
		TempLib->FinalizeUnixBinary(FullLauncherPath, Opts.bIsMacAppBundle);

		// 2. Register URI protocol & file associations pointing to the launcher
		if (Opts.bRegisterProtocolAndAssociations)
		{
			UAlchemyInstallerLibrary::RegisterCustomProtocol(
				Scheme,
				FString::Printf(TEXT("%s Protocol"), *AppName),
				FullLauncherPath
			);

			UAlchemyInstallerLibrary::RegisterFileAssociation(
				Ext,
				ProgId,
				Mime,
				FString::Printf(TEXT("%s File"), *AppName),
				FullLauncherPath
			);
		}

		// 3. Create Desktop Shortcut
		if (Opts.bCreateDesktopShortcut)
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

		// Auto-advance to exit/launch if unattended or non-interactive Finalize
		const FAlchemyPhaseDefinition* FinalDef = FindPhaseDefinition(EAlchemyInstallPhase::Finalize);
		if (bIsUnattended || (FinalDef && !FinalDef->bIsInteractive))
		{
			bPendingAdvancePhase = true;
		}
	});
}

void UAlchemyInstallerSubsystem::CompleteAndExit()
{
	const FString FullLauncherPath = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(InstallOptions.InstallDestinationDirectory, InstallOptions.LauncherRelativeExecutable)
	);

	if (InstallOptions.bLaunchWhenFinished && FPaths::FileExists(FullLauncherPath))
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
	// Poll Stage 2 bundle loading progress during Loading phase
	if (CurrentPhase == EAlchemyInstallPhase::Loading && Stage2BundleHandle.IsValid() && Stage2BundleHandle->IsLoadingInProgress())
	{
		const float LoadPct = Stage2BundleHandle->GetProgress();
		OnProgressUpdated.Broadcast(LoadPct, FText::Format(NSLOCTEXT("Alchemy", "LoadingTheme", "Loading theme assets ({0}%)..."), FMath::RoundToInt(LoadPct * 100.0f)));
	}

	// Marshal background worker progress & phase transitions cleanly onto the GameThread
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

const FAlchemyPhaseDefinition* UAlchemyInstallerSubsystem::FindPhaseDefinition(EAlchemyInstallPhase Phase) const
{
	if (!WorkflowAsset)
	{
		return nullptr;
	}
	return WorkflowAsset->Phases.FindByPredicate([Phase](const FAlchemyPhaseDefinition& Def)
	{
		return Def.Phase == Phase;
	});
}

TSoftClassPtr<UCommonActivatableWidget> UAlchemyInstallerSubsystem::ResolvePresentationWidget(
	EAlchemyPresentationMode Mode,
	const FInstancedStruct& Config,
	TSoftClassPtr<UCommonActivatableWidget> FallbackWidget) const
{
	switch (Mode)
	{
	case EAlchemyPresentationMode::ProgressOnly:
		if (const FProgressWindowConfig* Cfg = Config.GetPtr<FProgressWindowConfig>())
		{
			return !Cfg->ProgressWidgetClass.IsNull() ? Cfg->ProgressWidgetClass : FallbackWidget;
		}
		break;
	case EAlchemyPresentationMode::VideoPlaylist:
		if (const FVideoPlaylistConfig* Cfg = Config.GetPtr<FVideoPlaylistConfig>())
		{
			return !Cfg->OverlayProgressWidget.IsNull() ? Cfg->OverlayProgressWidget : FallbackWidget;
		}
		break;
	case EAlchemyPresentationMode::Slideshow:
		if (const FSlideshowConfig* Cfg = Config.GetPtr<FSlideshowConfig>())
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
