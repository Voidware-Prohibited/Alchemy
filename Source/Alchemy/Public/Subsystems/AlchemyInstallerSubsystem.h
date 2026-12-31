#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Engine/StreamableManager.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Types/AlchemyInstallerWorkflowDataAsset.h"
#include "Types/StructsCommon.h"
#include "Types/StructsPhase.h"
#include "AlchemyInstallerSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAlchemyPhaseChanged, EAlchemyInstallPhase, NewPhase, const FAlchemyPhaseDefinition&, PhaseConfig);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAlchemyProgressUpdated, float, NormalizedProgress, const FText&, StatusMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAlchemyInstallFailed, const FText&, ErrorMessage);

UCLASS()
class ALCHEMY_API UAlchemyInstallerSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAlchemyInstallerSubsystem, STATGROUP_Tickables); }
	virtual bool IsTickable() const override { return !IsTemplate(); }

	/** Called by your root HUD widget once its CommonActivatableWidgetStack is ready */
	UFUNCTION(BlueprintCallable, Category = "Alchemy|Installer")
	void RegisterRootWidgetStack(UCommonActivatableWidgetStack* InWidgetStack);

	/** Entry point once Stage 1 (PreLoadingScreen) has mounted the Theme .pak and loaded the Preload bundle */
	UFUNCTION(BlueprintCallable, Category = "Alchemy|Installer")
	void StartWorkflow(UAlchemyInstallerWorkflowDataAsset* InWorkflowAsset);

	/** Called by Home UI (e.g. "Install" button) or automatically in unattended mode */
	UFUNCTION(BlueprintCallable, Category = "Alchemy|Installer")
	void BeginInstallation(const FAlchemyInstallOptions& Options);

	/** Advances to the next phase in the workflow */
	UFUNCTION(BlueprintCallable, Category = "Alchemy|Installer")
	void AdvanceToNextPhase();

	/** Jumps directly to a specific phase */
	UFUNCTION(BlueprintCallable, Category = "Alchemy|Installer")
	void TransitionToPhase(EAlchemyInstallPhase TargetPhase);

	/** Launches the Aether Launcher (if enabled) or exits the installer */
	UFUNCTION(BlueprintCallable, Category = "Alchemy|Installer")
	void CompleteAndExit();

	UFUNCTION(BlueprintPure, Category = "Alchemy|Installer")
	EAlchemyInstallPhase GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintPure, Category = "Alchemy|Installer")
	bool IsUnattendedMode() const { return bIsUnattended; }

	UFUNCTION(BlueprintPure, Category = "Alchemy|Installer")
	UAlchemyInstallerWorkflowDataAsset* GetWorkflowAsset() const { return WorkflowAsset; }

	UPROPERTY(BlueprintAssignable, Category = "Alchemy|Installer")
	FOnAlchemyPhaseChanged OnPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Alchemy|Installer")
	FOnAlchemyProgressUpdated OnProgressUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Alchemy|Installer")
	FOnAlchemyInstallFailed OnInstallFailed;

private:
	void OnPostLoadMap(UWorld* LoadedWorld);
	void ApplyBootPhasePresentation(const FAlchemyNonInteractivePhaseConfig& BootConfig, EAlchemyInstallPhase Phase);
	void ApplyLoadingPhasePresentation(const FAlchemyLoadingPhaseConfig& LoadingConfig);
	void ApplyPhasePresentation(const FAlchemyPhaseDefinition& PhaseDef);
	void BlendToCameraAnchor(UWorld* World, const FGameplayTag& AnchorTag, float BlendTime);
	void PushWidgetClass(TSoftClassPtr<UCommonActivatableWidget> WidgetSoftClass);

	// Stage 2: Async "Workflow" Bundle Loading
	void StartStage2BundleLoad();
	void OnStage2BundleLoaded();

	// Stage 3: Phase Workers (Background Tasks)
	void ExecuteInstallPrerequisitesPhase();
	void ExecuteInstallPaksPhase();
	void ExecuteFinalizePhase();

	void ReportProgressThreadSafe(float Progress, const FString& Status);
	void ReportFailureThreadSafe(const FString& Error);

	FString ResolveGameExecutablePath() const;
	FString ResolveLauncherExecutablePath() const;

	const FAlchemyPhaseDefinition* FindPhaseDefinition(EAlchemyInstallPhase Phase) const;
	TSoftClassPtr<UCommonActivatableWidget> ResolvePresentationWidget(
		EAlchemyPresentationMode Mode,
		const FInstancedStruct& Config,
		TSoftClassPtr<UCommonActivatableWidget> FallbackWidget) const;

	UPROPERTY()
	TObjectPtr<UAlchemyInstallerWorkflowDataAsset> WorkflowAsset;

	UPROPERTY()
	TWeakObjectPtr<UCommonActivatableWidgetStack> RootWidgetStack;

	TSharedPtr<FStreamableHandle> Stage2BundleHandle;
	FDelegateHandle PostLoadMapHandle;

	EAlchemyInstallPhase CurrentPhase = EAlchemyInstallPhase::PreLoading;
	FAlchemyPhaseDefinition PendingPhaseAfterMapLoad;
	bool bHasPendingMapTransition = false;
	bool bIsUnattended = false;
	bool bBackgroundPresentationActive = false;

	FAlchemyInstallOptions InstallOptions;

	// Thread-safe progress/state bridge from UE::Tasks worker threads to GameThread
	std::atomic<float> AtomicProgress{ 0.0f };
	std::atomic<bool> bWorkerRunning{ false };
	FCriticalSection StatusMutex;
	FString LatestStatusText;
	FString PendingErrorText;
	bool bDirtyProgress = false;
	bool bPendingAdvancePhase = false;
};
