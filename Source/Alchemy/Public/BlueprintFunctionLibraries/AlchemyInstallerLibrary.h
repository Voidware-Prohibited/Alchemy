// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Types/StructsCommon.h"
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
	
	UFUNCTION(BlueprintCallable)
	void FinalizeUnixBinary(const FString& AppOrBinaryPath, bool bIsMacAppBundle);

	static void ApplyPreLoadRenderWindowProperties(const FAlchemyWindowConfig& Config);
	/** Configures main viewport window dimensions, topmost state, and title-bar buttons (minimize, maximize, resize, close). */
	UFUNCTION(BlueprintCallable, Category = "Alchemy|Window")
	static void ApplyWindowProperties(const FAlchemyWindowConfig& Config);
	static void ApplyWindowPropertiesToSWindow(TSharedPtr<SWindow> TargetWindow, const FAlchemyWindowConfig& Config);

	// ========================================================================
	// Installation & Registration
	// ========================================================================

	/**
	 * 1. Registers a custom URI protocol (e.g., "mygame://") pointing to a target executable or .app bundle.
	 * @param ProtocolScheme   Scheme name without "://" (e.g., "mygame")
	 * @param Description      Human-readable protocol name
	 * @param TargetExecutablePath Full path to the launcher executable (or .app bundle on macOS)
	 */
	UFUNCTION(BlueprintCallable, Category = "Platform|Integration")
	static bool RegisterCustomProtocol(
		const FString& ProtocolScheme,
		const FString& Description,
		const FString& TargetExecutablePath);

	/**
	 * 2. Registers a custom file extension association (e.g., ".myreplay") to open with a target executable.
	 * @param Extension        File extension with leading dot (e.g., ".myreplay")
	 * @param ProgId           Unique programmatic identifier (e.g., "MyGame.ReplayFile")
	 * @param MimeType         MIME type (e.g., "application/x-mygame-replay")
	 * @param Description      File type description shown in OS file managers
	 * @param TargetExecutablePath Full path to the launcher executable (or .app bundle on macOS)
	 * @param IconPath         Optional path to icon file (.ico on Win, .png/.svg on Linux, .icns on Mac)
	 */
	UFUNCTION(BlueprintCallable, Category = "Platform|Integration")
	static bool RegisterFileAssociation(
		const FString& Extension,
		const FString& ProgId,
		const FString& MimeType,
		const FString& Description,
		const FString& TargetExecutablePath,
		const FString& IconPath = TEXT(""));

	/**
	 * 3. Creates a desktop shortcut (Windows .lnk, Linux .desktop, macOS Finder Alias).
	 * @param ShortcutName     Display name on the desktop (without extension)
	 * @param TargetPath       Full path to executable or .app bundle
	 * @param Arguments        Optional CLI flags passed when launched via shortcut
	 * @param Description      Tooltip / comment
	 * @param IconPath         Optional custom icon path
	 */
	UFUNCTION(BlueprintCallable, Category = "Platform|Integration")
	static bool CreateDesktopShortcut(
		const FString& ShortcutName,
		const FString& TargetPath,
		const FString& Arguments = TEXT(""),
		const FString& Description = TEXT(""),
		const FString& IconPath = TEXT(""));

	// ========================================================================
	// Uninstallation & Cleanup
	// ========================================================================

	/**
	 * 4. Removes a previously registered custom URI protocol across Windows, Linux, and macOS.
	 * @param ProtocolScheme       Scheme name without "://" (e.g., "mygame")
	 * @param TargetExecutablePath Optional path to macOS .app bundle (needed on macOS to unregister via lsregister)
	 */
	UFUNCTION(BlueprintCallable, Category = "Platform|Uninstall")
	static bool UnregisterCustomProtocol(
		const FString& ProtocolScheme,
		const FString& TargetExecutablePath = TEXT(""));

	/**
	 * 5. Removes a previously registered file extension association across Windows, Linux, and macOS.
	 * @param Extension            File extension with leading dot (e.g., ".myreplay")
	 * @param ProgId               Programmatic identifier used during registration (e.g., "MyGame.ReplayFile")
	 * @param TargetExecutablePath Optional path to macOS .app bundle (needed on macOS to unregister via lsregister)
	 */
	UFUNCTION(BlueprintCallable, Category = "Platform|Uninstall")
	static bool UnregisterFileAssociation(
		const FString& Extension,
		const FString& ProgId,
		const FString& TargetExecutablePath = TEXT(""));

	/**
	 * 6. Removes a desktop shortcut (Windows .lnk, Linux .desktop, macOS Finder Alias).
	 * @param ShortcutName     Display name on the desktop (without extension)
	 */
	UFUNCTION(BlueprintCallable, Category = "Platform|Uninstall")
	static bool RemoveDesktopShortcut(const FString& ShortcutName);

	// ========================================================================
	// Application Lifecycle
	// ========================================================================

	/**
	 * 7. Shows a native OS confirmation dialog; if confirmed, relaunches the application and exits.
	 * @param DialogTitle      Modal window title
	 * @param DialogMessage    Body text explaining why a restart is required
	 * @param ExtraLaunchArgs  Additional CLI arguments to pass to the restarted instance
	 * @param bPreserveCurrentArgs If true, appends current process CLI arguments
	 * @return True if user confirmed and restart sequence was initiated
	 */
	UFUNCTION(BlueprintCallable, Category = "Platform|Lifecycle")
	static bool PromptAndRestartApplication(
		const FString& DialogTitle,
		const FString& DialogMessage,
		const FString& ExtraLaunchArgs = TEXT(""),
		bool bPreserveCurrentArgs = true);

	/**
	 * 8. Launches an external launcher binary (or macOS .app bundle) and optionally exits the current process.
	 * @param LauncherPath     Path to launcher executable or .app bundle
	 * @param Arguments        CLI arguments passed to the launcher
	 * @param bQuitCurrentApp  If true, cleanly shuts down this UE instance after spawning the launcher
	 */
	UFUNCTION(BlueprintCallable, Category = "Platform|Lifecycle")
	static bool LaunchExternalLauncher(
		const FString& LauncherPath,
		const FString& Arguments = TEXT(""),
		bool bQuitCurrentApp = true);	
};
