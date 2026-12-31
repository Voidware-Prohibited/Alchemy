// Fill out your copyright notice in the Description page of Project Settings.

#include "BlueprintFunctionLibraries/AlchemyInstallerLibrary.h"
#include "Misc/SecureHash.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericWindow.h"
#include "GenericPlatform/GenericApplication.h"
#include "PreLoadScreenManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericWindow.h"
#include "GenericPlatform/GenericApplication.h"
#if PLATFORM_LINUX || PLATFORM_MAC
#include <sys/stat.h>
#endif
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformFileManager.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <shobjidl.h>
#include "Windows/HideWindowsPlatformTypes.h"
#elif PLATFORM_LINUX
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#elif PLATFORM_MAC
#import <Cocoa/Cocoa.h>
#endif

void UAlchemyInstallerLibrary::ApplyPreLoadRenderWindowProperties(const FAlchemyWindowConfig& Config)
{
	if (FPreLoadScreenManager* PreLoadMgr = FPreLoadScreenManager::Get())
	{
		TSharedPtr<SWindow> RenderWindow = PreLoadMgr->GetRenderWindow();
		ApplyWindowPropertiesToSWindow(RenderWindow, Config);
	}
}

void UAlchemyInstallerLibrary::ApplyWindowProperties(const FAlchemyWindowConfig& Config)
{
#if WITH_EDITOR
	if (GIsEditor)
	{
		return;
	}
#endif

	if (GEngine && GEngine->GameViewport)
	{
		ApplyWindowPropertiesToSWindow(GEngine->GameViewport->GetWindow(), Config);
	}
}

void UAlchemyInstallerLibrary::ApplyWindowPropertiesToSWindow(TSharedPtr<SWindow> TargetWindow, const FAlchemyWindowConfig& Config)
{
	if (!TargetWindow.IsValid())
	{
		return;
	}

	// 1. Slate Title, Mode, Resize Rule, Size, and Centering
	if (!Config.WindowTitle.IsEmpty())
	{
		TargetWindow->SetTitle(FText::FromString(Config.WindowTitle));
	}

	TargetWindow->SetWindowMode(EWindowMode::Windowed);
	TargetWindow->SetSizingRule(Config.bAllowResize ? ESizingRule::UserSized : ESizingRule::FixedSize);
	TargetWindow->Resize(FVector2D(Config.Size.X, Config.Size.Y));

	if (Config.bCenterOnScreen)
	{
		FDisplayMetrics DisplayMetrics;
		FDisplayMetrics::RebuildDisplayMetrics(DisplayMetrics);
		const FPlatformRect WorkArea = DisplayMetrics.PrimaryDisplayWorkAreaRect;
		const float PosX = WorkArea.Left + ((WorkArea.Right - WorkArea.Left) - Config.Size.X) * 0.5f;
		const float PosY = WorkArea.Top + ((WorkArea.Bottom - WorkArea.Top) - Config.Size.Y) * 0.5f;
		TargetWindow->MoveWindowTo(FVector2D(PosX, PosY));
	}

	// 2. Slate Close Override (protects borderless and OS-bordered windows)
	if (Config.bAllowClose)
	{
		TargetWindow->SetRequestDestroyWindowOverride(FRequestDestroyWindowOverride());
	}
	else
	{
		TargetWindow->SetRequestDestroyWindowOverride(
			FRequestDestroyWindowOverride::CreateLambda([](const TSharedRef<SWindow>&) {})
		);
	}

	// 3. Native OS Window Handle Adjustments
	TSharedPtr<FGenericWindow> NativeWindow = TargetWindow->GetNativeWindow();
	if (!NativeWindow.IsValid())
	{
		return;
	}

	void* OSHandle = NativeWindow->GetOSWindowHandle();
	if (!OSHandle)
	{
		return;
	}

#if PLATFORM_WINDOWS
	HWND Hwnd = static_cast<HWND>(OSHandle);

	LONG_PTR Style = GetWindowLongPtr(Hwnd, GWL_STYLE);
	Style = Config.bAllowMinimize ? (Style | WS_MINIMIZEBOX) : (Style & ~WS_MINIMIZEBOX);
	Style = Config.bAllowMaximize ? (Style | WS_MAXIMIZEBOX) : (Style & ~WS_MAXIMIZEBOX);
	Style = Config.bAllowResize   ? (Style | WS_THICKFRAME)  : (Style & ~WS_THICKFRAME);
	SetWindowLongPtr(Hwnd, GWL_STYLE, Style);

	if (HMENU SysMenu = GetSystemMenu(Hwnd, false))
	{
		EnableMenuItem(
			SysMenu,
			SC_CLOSE,
			MF_BYCOMMAND | (Config.bAllowClose ? MF_ENABLED : (MF_DISABLED | MF_GRAYED))
		);
	}

	HWND InsertAfter = Config.bAlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST;
	SetWindowPos(Hwnd, InsertAfter, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);

#elif PLATFORM_LINUX
	Display* XDisplay = XOpenDisplay(nullptr);
	if (XDisplay)
	{
		Window XWin = reinterpret_cast<Window>(OSHandle);

		Atom WmState = XInternAtom(XDisplay, "_NET_WM_STATE", False);
		Atom WmAbove = XInternAtom(XDisplay, "_NET_WM_STATE_ABOVE", False);

		XEvent StateEvent = {};
		StateEvent.xclient.type = ClientMessage;
		StateEvent.xclient.window = XWin;
		StateEvent.xclient.message_type = WmState;
		StateEvent.xclient.format = 32;
		StateEvent.xclient.data.l[0] = Config.bAlwaysOnTop ? 1 : 0;
		StateEvent.xclient.data.l[1] = WmAbove;
		XSendEvent(XDisplay, DefaultRootWindow(XDisplay), False, SubstructureRedirectMask | SubstructureNotifyMask, &StateEvent);

		struct FMotifWmHints
		{
			unsigned long Flags;
			unsigned long Functions;
			unsigned long Decorations;
			long InputMode;
			unsigned long Status;
		};

		constexpr unsigned long MWM_HINTS_FUNCTIONS = (1L << 0);
		constexpr unsigned long MWM_FUNC_RESIZE     = (1L << 1);
		constexpr unsigned long MWM_FUNC_MOVE       = (1L << 2);
		constexpr unsigned long MWM_FUNC_MINIMIZE   = (1L << 3);
		constexpr unsigned long MWM_FUNC_MAXIMIZE   = (1L << 4);
		constexpr unsigned long MWM_FUNC_CLOSE      = (1L << 5);

		FMotifWmHints Hints = {};
		Hints.Flags = MWM_HINTS_FUNCTIONS;
		Hints.Functions = MWM_FUNC_MOVE;
		if (Config.bAllowResize)   { Hints.Functions |= MWM_FUNC_RESIZE; }
		if (Config.bAllowMinimize) { Hints.Functions |= MWM_FUNC_MINIMIZE; }
		if (Config.bAllowMaximize) { Hints.Functions |= MWM_FUNC_MAXIMIZE; }
		if (Config.bAllowClose)    { Hints.Functions |= MWM_FUNC_CLOSE; }

		Atom MotifAtom = XInternAtom(XDisplay, "_MOTIF_WM_HINTS", False);
		XChangeProperty(XDisplay, XWin, MotifAtom, MotifAtom, 32, PropModeReplace, reinterpret_cast<unsigned char*>(&Hints), 5);

		XFlush(XDisplay);
		XCloseDisplay(XDisplay);
	}
#endif
}

void UAlchemyInstallerLibrary::CopyGameFiles(FString Source, FString Destination) {
    AsyncTask(ENamedThreads::AnyBackgroundHiPriTask, [Source, Destination]() {
        IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
        // Use PlatformFile.CopyDirectoryTree for folder structure
        bool bSuccess = PlatformFile.CopyDirectoryTree(*Destination, *Source, true);
        
        AsyncTask(ENamedThreads::GameThread, [bSuccess]() {
            // Update UMG ProgressBar via Event Dispatcher
        });
    });
}


FString UAlchemyInstallerLibrary::CalculatePakHash(FString FilePath) {
    IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
    TUniquePtr<IFileHandle> FileHandle(PlatformFile.OpenRead(*FilePath));

    if (!FileHandle)
    {
        return FString();
    }

    FMD5 MD5Gen;
    uint8 Buffer[8192]; // 8KB Chunk size
    int64 FileSize = FileHandle->Size();
    int64 TotalRead = 0;

    while (TotalRead < FileSize)
    {
        int64 BytesToRead = FMath::Min(8192LL, FileSize - TotalRead);
        if (FileHandle->Read(Buffer, BytesToRead))
        {
            MD5Gen.Update(Buffer, BytesToRead);
            TotalRead += BytesToRead;
        }
        else
        {
            break; // Read error
        }
    }

    uint8 Hash[16];
    MD5Gen.Final(Hash);

    // Convert binary hash to hex string
    FString HashString = "";
    for (int32 i = 0; i < 16; ++i)
    {
        HashString += FString::Printf(TEXT("%02x"), Hash[i]);
    }
    return HashString;
}

void UAlchemyInstallerLibrary::FinalizeUnixBinary(const FString& AppOrBinaryPath, bool bIsMacAppBundle)
{
#if PLATFORM_LINUX || PLATFORM_MAC
    chmod(TCHAR_TO_UTF8(*AppOrBinaryPath), 0755);
#endif

#if PLATFORM_MAC
    if (bIsMacAppBundle)
    {
        int32 ReturnCode = 0;
        FPlatformProcess::ExecProcess(
            TEXT("/usr/bin/xattr"),
            *FString::Printf(TEXT("-dr com.apple.quarantine \"%s\""), *AppOrBinaryPath),
            &ReturnCode, nullptr, nullptr
        );
    }
#endif
}

namespace PlatformIntegrationInternal
{
#if PLATFORM_WINDOWS
	bool WriteRegistryString(HKEY RootKey, const FString& SubKey, const FString& ValueName, const FString& Data)
	{
		HKEY hKey = nullptr;
		LONG Result = RegCreateKeyExW(
			RootKey,
			*SubKey,
			0,
			nullptr,
			REG_OPTION_NON_VOLATILE,
			KEY_WRITE,
			nullptr,
			&hKey,
			nullptr);

		if (Result != ERROR_SUCCESS || !hKey)
		{
			return false;
		}

		const wchar_t* ValNamePtr = ValueName.IsEmpty() ? nullptr : *ValueName;
		const DWORD ByteSize = static_cast<DWORD>((Data.Len() + 1) * sizeof(wchar_t));

		Result = RegSetValueExW(
			hKey,
			ValNamePtr,
			0,
			REG_SZ,
			reinterpret_cast<const BYTE*>(*Data),
			ByteSize);

		RegCloseKey(hKey);
		return (Result == ERROR_SUCCESS);
	}

	bool DeleteRegistryTree(HKEY RootKey, const FString& SubKey)
	{
		if (SubKey.IsEmpty())
		{
			return false;
		}

		LONG Result = RegDeleteTreeW(RootKey, *SubKey);
		return (Result == ERROR_SUCCESS || Result == ERROR_FILE_NOT_FOUND);
	}

	void NotifyWindowsShellChange()
	{
		SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
	}
#endif

#if PLATFORM_LINUX
	FString GetLinuxApplicationsDir()
	{
		FString Dir = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT(".local/share/applications"));
		IFileManager::Get().MakeDirectory(*Dir, true);
		return Dir;
	}

	void RefreshLinuxDesktopDatabase(const FString& AppsDir)
	{
		int32 ReturnCode = 0;
		FString OutStd, OutErr;
		FPlatformProcess::ExecProcess(
			TEXT("/usr/bin/update-desktop-database"),
			*FString::Printf(TEXT("\"%s\""), *AppsDir),
			&ReturnCode,
			&OutStd,
			&OutErr);
	}

	void RefreshLinuxMimeDatabase(const FString& UserMimeDir)
	{
		int32 ReturnCode = 0;
		FString OutStd, OutErr;
		FPlatformProcess::ExecProcess(
			TEXT("/usr/bin/update-mime-database"),
			*FString::Printf(TEXT("\"%s\""), *UserMimeDir),
			&ReturnCode,
			&OutStd,
			&OutErr);
	}

	void RemoveDesktopEntryFromMimeAppsList(const FString& DesktopFileName)
	{
		const FString MimeAppsPath = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT(".config/mimeapps.list"));
		if (!FPaths::FileExists(MimeAppsPath))
		{
			return;
		}

		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *MimeAppsPath))
		{
			return;
		}

		bool bModified = false;
		for (int32 i = Lines.Num() - 1; i >= 0; --i)
		{
			if (Lines[i].Contains(DesktopFileName))
			{
				// Handle semicolon-separated handler lists (e.g., mime=foo.desktop;bar.desktop;)
				int32 EqIdx = INDEX_NONE;
				if (Lines[i].FindChar(TEXT('='), EqIdx))
				{
					FString Key = Lines[i].Left(EqIdx + 1);
					FString Value = Lines[i].Mid(EqIdx + 1);
					Value.ReplaceInline(*(DesktopFileName + TEXT(";")), TEXT(""));
					Value.ReplaceInline(*DesktopFileName, TEXT(""));

					if (Value.TrimStartAndEnd().IsEmpty())
					{
						Lines.RemoveAt(i);
					}
					else
					{
						Lines[i] = Key + Value;
					}
					bModified = true;
				}
			}
		}

		if (bModified)
		{
			FFileHelper::SaveStringArrayToFile(Lines, *MimeAppsPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
	}
#endif

#if PLATFORM_MAC
	FString ResolveMacAppBundlePath(const FString& InputPath)
	{
		FString Normalized = FPaths::ConvertRelativePathToFull(InputPath);
		int32 AppIndex = Normalized.Find(TEXT(".app"), ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		if (AppIndex != INDEX_NONE)
		{
			return Normalized.Left(AppIndex + 4);
		}
		return Normalized;
	}

	bool RunPlistBuddy(const FString& PlistPath, const FString& Command)
	{
		int32 ReturnCode = 0;
		FString OutStd, OutErr;
		FString Args = FString::Printf(TEXT("-c \"%s\" \"%s\""), *Command, *PlistPath);
		FPlatformProcess::ExecProcess(TEXT("/usr/libexec/PlistBuddy"), *Args, &ReturnCode, &OutStd, &OutErr);
		return ReturnCode == 0;
	}

	void RefreshMacLaunchServices(const FString& AppBundlePath)
	{
		const FString LsRegister = TEXT("/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister");
		int32 ReturnCode = 0;
		FString OutStd, OutErr;
		FPlatformProcess::ExecProcess(*LsRegister, *FString::Printf(TEXT("-f \"%s\""), *AppBundlePath), &ReturnCode, &OutStd, &OutErr);
	}

	void UnregisterMacLaunchServices(const FString& AppBundlePath)
	{
		const FString LsRegister = TEXT("/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister");
		int32 ReturnCode = 0;
		FString OutStd, OutErr;
		FPlatformProcess::ExecProcess(*LsRegister, *FString::Printf(TEXT("-u \"%s\""), *AppBundlePath), &ReturnCode, &OutStd, &OutErr);
	}
#endif
}


// ============================================================================
// 1. Cross-Platform Custom Protocol Registration
// ============================================================================
bool UAlchemyInstallerLibrary::RegisterCustomProtocol(
	const FString& ProtocolScheme,
	const FString& Description,
	const FString& TargetExecutablePath)
{
	if (ProtocolScheme.IsEmpty() || TargetExecutablePath.IsEmpty())
	{
		return false;
	}

	FString CleanScheme = ProtocolScheme.ToLower();
	CleanScheme.ReplaceInline(TEXT("://"), TEXT(""));
	FString FullExePath = FPaths::ConvertRelativePathToFull(TargetExecutablePath);
	FPaths::MakePlatformFilename(FullExePath);

#if PLATFORM_WINDOWS
	const FString BaseKey = FString::Printf(TEXT("Software\\Classes\\%s"), *CleanScheme);
	const FString CommandKey = BaseKey + TEXT("\\shell\\open\\command");
	const FString IconKey = BaseKey + TEXT("\\DefaultIcon");

	bool bSuccess = true;
	bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, BaseKey, TEXT(""), Description);
	bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, BaseKey, TEXT("URL Protocol"), TEXT(""));
	bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, IconKey, TEXT(""), FString::Printf(TEXT("\"%s\",0"), *FullExePath));
	bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, CommandKey, TEXT(""), FString::Printf(TEXT("\"%s\" \"%%1\""), *FullExePath));

	if (bSuccess)
	{
		PlatformIntegrationInternal::NotifyWindowsShellChange();
	}
	return bSuccess;

#elif PLATFORM_LINUX
	const FString AppsDir = PlatformIntegrationInternal::GetLinuxApplicationsDir();
	const FString DesktopFileName = FString::Printf(TEXT("%s-handler.desktop"), *CleanScheme);
	const FString DesktopFilePath = FPaths::Combine(AppsDir, DesktopFileName);

	const FString Content = FString::Printf(
		TEXT("[Desktop Entry]\n")
		TEXT("Name=%s\n")
		TEXT("Exec=\"%s\" %%u\n")
		TEXT("Type=Application\n")
		TEXT("Terminal=false\n")
		TEXT("NoDisplay=true\n")
		TEXT("MimeType=x-scheme-handler/%s;\n"),
		*Description,
		*FullExePath,
		*CleanScheme);

	if (!FFileHelper::SaveStringToFile(Content, *DesktopFilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		return false;
	}

	PlatformIntegrationInternal::RefreshLinuxDesktopDatabase(AppsDir);

	int32 ReturnCode = 0;
	FString OutStd, OutErr;
	FPlatformProcess::ExecProcess(
		TEXT("/usr/bin/xdg-mime"),
		*FString::Printf(TEXT("default \"%s\" x-scheme-handler/%s"), *DesktopFileName, *CleanScheme),
		&ReturnCode,
		&OutStd,
		&OutErr);

	return ReturnCode == 0;

#elif PLATFORM_MAC
	const FString AppBundle = PlatformIntegrationInternal::ResolveMacAppBundlePath(FullExePath);
	const FString PlistPath = FPaths::Combine(AppBundle, TEXT("Contents/Info.plist"));
	if (!FPaths::FileExists(PlistPath))
	{
		return false;
	}

	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Add :CFBundleURLTypes array"));
	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Add :CFBundleURLTypes:0 dict"));
	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, FString::Printf(TEXT("Add :CFBundleURLTypes:0:CFBundleURLName string '%s'"), *Description));
	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Add :CFBundleURLTypes:0:CFBundleURLSchemes array"));
	bool bAdded = PlatformIntegrationInternal::RunPlistBuddy(PlistPath, FString::Printf(TEXT("Add :CFBundleURLTypes:0:CFBundleURLSchemes:0 string '%s'"), *CleanScheme));

	PlatformIntegrationInternal::RefreshMacLaunchServices(AppBundle);
	return bAdded;

#else
	return false;
#endif
}

// ============================================================================
// 2. Cross-Platform File Association Registration
// ============================================================================
bool UAlchemyInstallerLibrary::RegisterFileAssociation(
	const FString& Extension,
	const FString& ProgId,
	const FString& MimeType,
	const FString& Description,
	const FString& TargetExecutablePath,
	const FString& IconPath)
{
	if (Extension.IsEmpty() || ProgId.IsEmpty() || TargetExecutablePath.IsEmpty())
	{
		return false;
	}

	FString CleanExt = Extension.StartsWith(TEXT(".")) ? Extension.ToLower() : (TEXT(".") + Extension.ToLower());
	FString FullExePath = FPaths::ConvertRelativePathToFull(TargetExecutablePath);
	FPaths::MakePlatformFilename(FullExePath);

	FString FullIconPath = IconPath.IsEmpty() ? FullExePath : FPaths::ConvertRelativePathToFull(IconPath);
	FPaths::MakePlatformFilename(FullIconPath);

#if PLATFORM_WINDOWS
	const FString ExtKey = FString::Printf(TEXT("Software\\Classes\\%s"), *CleanExt);
	const FString ProgKey = FString::Printf(TEXT("Software\\Classes\\%s"), *ProgId);
	const FString IconKey = ProgKey + TEXT("\\DefaultIcon");
	const FString CommandKey = ProgKey + TEXT("\\shell\\open\\command");

	bool bSuccess = true;
	bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, ExtKey, TEXT(""), ProgId);
	if (!MimeType.IsEmpty())
	{
		bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, ExtKey, TEXT("Content Type"), MimeType);
	}

	bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, ProgKey, TEXT(""), Description);
	const FString FormattedIcon = IconPath.IsEmpty() ? FString::Printf(TEXT("\"%s\",0"), *FullExePath) : FString::Printf(TEXT("\"%s\""), *FullIconPath);
	bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, IconKey, TEXT(""), FormattedIcon);
	bSuccess &= PlatformIntegrationInternal::WriteRegistryString(HKEY_CURRENT_USER, CommandKey, TEXT(""), FString::Printf(TEXT("\"%s\" \"%%1\""), *FullExePath));

	if (bSuccess)
	{
		PlatformIntegrationInternal::NotifyWindowsShellChange();
	}
	return bSuccess;

#elif PLATFORM_LINUX
	const FString EffectiveMime = MimeType.IsEmpty() ? FString::Printf(TEXT("application/x-%s"), *ProgId.ToLower()) : MimeType;
	const FString MimePackagesDir = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT(".local/share/mime/packages"));
	IFileManager::Get().MakeDirectory(*MimePackagesDir, true);

	const FString XmlPath = FPaths::Combine(MimePackagesDir, FString::Printf(TEXT("%s.xml"), *ProgId.ToLower()));
	const FString XmlContent = FString::Printf(
		TEXT("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n")
		TEXT("<mime-info xmlns=\"http://freedesktop.org\">\n")
		TEXT("  <mime-type type=\"%s\">\n")
		TEXT("    <comment>%s</comment>\n")
		TEXT("    <glob pattern=\"*%s\"/>\n")
		TEXT("  </mime-type>\n")
		TEXT("</mime-info>\n"),
		*EffectiveMime,
		*Description,
		*CleanExt);

	if (!FFileHelper::SaveStringToFile(XmlContent, *XmlPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		return false;
	}

	const FString UserMimeDir = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT(".local/share/mime"));
	PlatformIntegrationInternal::RefreshLinuxMimeDatabase(UserMimeDir);

	const FString AppsDir = PlatformIntegrationInternal::GetLinuxApplicationsDir();
	const FString DesktopFileName = FString::Printf(TEXT("%s.desktop"), *ProgId.ToLower());
	const FString DesktopFilePath = FPaths::Combine(AppsDir, DesktopFileName);

	const FString DesktopContent = FString::Printf(
		TEXT("[Desktop Entry]\n")
		TEXT("Name=%s\n")
		TEXT("Exec=\"%s\" %%f\n")
		TEXT("Icon=%s\n")
		TEXT("Type=Application\n")
		TEXT("Terminal=false\n")
		TEXT("NoDisplay=true\n")
		TEXT("MimeType=%s;\n"),
		*Description,
		*FullExePath,
		*FullIconPath,
		*EffectiveMime);

	if (!FFileHelper::SaveStringToFile(DesktopContent, *DesktopFilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		return false;
	}

	PlatformIntegrationInternal::RefreshLinuxDesktopDatabase(AppsDir);

	int32 ReturnCode = 0;
	FString OutStd, OutErr;
	FPlatformProcess::ExecProcess(
		TEXT("/usr/bin/xdg-mime"),
		*FString::Printf(TEXT("default \"%s\" %s"), *DesktopFileName, *EffectiveMime),
		&ReturnCode,
		&OutStd,
		&OutErr);

	return ReturnCode == 0;

#elif PLATFORM_MAC
	const FString AppBundle = PlatformIntegrationInternal::ResolveMacAppBundlePath(FullExePath);
	const FString PlistPath = FPaths::Combine(AppBundle, TEXT("Contents/Info.plist"));
	if (!FPaths::FileExists(PlistPath))
	{
		return false;
	}

	FString RawExt = CleanExt;
	RawExt.RemoveFromStart(TEXT("."));

	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Add :CFBundleDocumentTypes array"));
	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Add :CFBundleDocumentTypes:0 dict"));
	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, FString::Printf(TEXT("Add :CFBundleDocumentTypes:0:CFBundleTypeName string '%s'"), *Description));
	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Add :CFBundleDocumentTypes:0:CFBundleTypeRole string 'Editor'"));
	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Add :CFBundleDocumentTypes:0:LSHandlerRank string 'Owner'"));
	PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Add :CFBundleDocumentTypes:0:CFBundleTypeExtensions array"));
	bool bAdded = PlatformIntegrationInternal::RunPlistBuddy(PlistPath, FString::Printf(TEXT("Add :CFBundleDocumentTypes:0:CFBundleTypeExtensions:0 string '%s'"), *RawExt));

	PlatformIntegrationInternal::RefreshMacLaunchServices(AppBundle);
	return bAdded;

#else
	return false;
#endif
}

// ============================================================================
// 3. Cross-Platform Adding Desktop Shortcut
// ============================================================================
bool UAlchemyInstallerLibrary::CreateDesktopShortcut(
	const FString& ShortcutName,
	const FString& TargetPath,
	const FString& Arguments,
	const FString& Description,
	const FString& IconPath)
{
	if (ShortcutName.IsEmpty() || TargetPath.IsEmpty())
	{
		return false;
	}

	FString FullTarget = FPaths::ConvertRelativePathToFull(TargetPath);
	FPaths::MakePlatformFilename(FullTarget);
	FString WorkingDir = FPaths::GetPath(FullTarget);

#if PLATFORM_WINDOWS
	wchar_t DesktopPath[MAX_PATH] = { 0 };
	if (FAILED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, DesktopPath)))
	{
		return false;
	}

	const FString LnkPath = FPaths::Combine(FString(DesktopPath), ShortcutName + TEXT(".lnk"));

	HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	IShellLinkW* pShellLink = nullptr;
	HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&pShellLink));

	bool bSuccess = false;
	if (SUCCEEDED(hr) && pShellLink)
	{
		pShellLink->SetPath(*FullTarget);
		pShellLink->SetWorkingDirectory(*WorkingDir);
		if (!Arguments.IsEmpty())
		{
			pShellLink->SetArguments(*Arguments);
		}
		if (!Description.IsEmpty())
		{
			pShellLink->SetDescription(*Description);
		}
		if (!IconPath.IsEmpty())
		{
			FString FullIcon = FPaths::ConvertRelativePathToFull(IconPath);
			FPaths::MakePlatformFilename(FullIcon);
			pShellLink->SetIconLocation(*FullIcon, 0);
		}

		IPersistFile* pPersistFile = nullptr;
		if (SUCCEEDED(pShellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pPersistFile))) && pPersistFile)
		{
			bSuccess = SUCCEEDED(pPersistFile->Save(*LnkPath, true));
			pPersistFile->Release();
		}
		pShellLink->Release();
	}

	if (SUCCEEDED(hrInit))
	{
		CoUninitialize();
	}
	return bSuccess;

#elif PLATFORM_LINUX
	const FString DesktopDir = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT("Desktop"));
	IFileManager::Get().MakeDirectory(*DesktopDir, true);

	const FString DesktopFile = FPaths::Combine(DesktopDir, ShortcutName + TEXT(".desktop"));
	const FString ExecLine = Arguments.IsEmpty()
		? FString::Printf(TEXT("\"%s\""), *FullTarget)
		: FString::Printf(TEXT("\"%s\" %s"), *FullTarget, *Arguments);

	FString Content = FString::Printf(
		TEXT("[Desktop Entry]\n")
		TEXT("Version=1.0\n")
		TEXT("Type=Application\n")
		TEXT("Name=%s\n")
		TEXT("Comment=%s\n")
		TEXT("Exec=%s\n")
		TEXT("Path=%s\n")
		TEXT("Terminal=false\n"),
		*ShortcutName,
		*Description,
		*ExecLine,
		*WorkingDir);

	if (!IconPath.IsEmpty())
	{
		FString FullIcon = FPaths::ConvertRelativePathToFull(IconPath);
		Content += FString::Printf(TEXT("Icon=%s\n"), *FullIcon);
	}

	if (!FFileHelper::SaveStringToFile(Content, *DesktopFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		return false;
	}

	int32 ReturnCode = 0;
	FString OutStd, OutErr;
	FPlatformProcess::ExecProcess(TEXT("/bin/chmod"), *FString::Printf(TEXT("+x \"%s\""), *DesktopFile), &ReturnCode, &OutStd, &OutErr);
	return ReturnCode == 0;

#elif PLATFORM_MAC
	const FString AppBundle = PlatformIntegrationInternal::ResolveMacAppBundlePath(FullTarget);
	const FString DesktopDir = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT("Desktop"));

	const FString AppleScript = FString::Printf(
		TEXT("tell application \"Finder\" to make alias file to POSIX file \"%s\" at POSIX file \"%s\" with properties {name:\"%s\"}"),
		*AppBundle,
		*DesktopDir,
		*ShortcutName);

	int32 ReturnCode = 0;
	FString OutStd, OutErr;
	FPlatformProcess::ExecProcess(TEXT("/usr/bin/osascript"), *FString::Printf(TEXT("-e '%s'"), *AppleScript), &ReturnCode, &OutStd, &OutErr);
	return ReturnCode == 0;

#else
	return false;
#endif
}

// ============================================================================
// 4. Cross-Platform Custom Protocol Unregistration (Cleanup)
// ============================================================================
bool UAlchemyInstallerLibrary::UnregisterCustomProtocol(
	const FString& ProtocolScheme,
	const FString& TargetExecutablePath)
{
	if (ProtocolScheme.IsEmpty())
	{
		return false;
	}

	FString CleanScheme = ProtocolScheme.ToLower();
	CleanScheme.ReplaceInline(TEXT("://"), TEXT(""));

#if PLATFORM_WINDOWS
	const FString BaseKey = FString::Printf(TEXT("Software\\Classes\\%s"), *CleanScheme);
	const bool bDeleted = PlatformIntegrationInternal::DeleteRegistryTree(HKEY_CURRENT_USER, BaseKey);
	if (bDeleted)
	{
		PlatformIntegrationInternal::NotifyWindowsShellChange();
	}
	return bDeleted;

#elif PLATFORM_LINUX
	const FString AppsDir = PlatformIntegrationInternal::GetLinuxApplicationsDir();
	const FString DesktopFileName = FString::Printf(TEXT("%s-handler.desktop"), *CleanScheme);
	const FString DesktopFilePath = FPaths::Combine(AppsDir, DesktopFileName);

	bool bSuccess = true;
	if (FPaths::FileExists(DesktopFilePath))
	{
		bSuccess = IFileManager::Get().Delete(*DesktopFilePath, false, true);
	}

	PlatformIntegrationInternal::RemoveDesktopEntryFromMimeAppsList(DesktopFileName);
	PlatformIntegrationInternal::RefreshLinuxDesktopDatabase(AppsDir);
	return bSuccess;

#elif PLATFORM_MAC
	if (TargetExecutablePath.IsEmpty())
	{
		return false;
	}

	const FString AppBundle = PlatformIntegrationInternal::ResolveMacAppBundlePath(TargetExecutablePath);
	const FString PlistPath = FPaths::Combine(AppBundle, TEXT("Contents/Info.plist"));
	if (FPaths::FileExists(PlistPath))
	{
		PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Delete :CFBundleURLTypes"));
	}

	PlatformIntegrationInternal::UnregisterMacLaunchServices(AppBundle);
	return true;

#else
	return false;
#endif
}

// ============================================================================
// 5. Cross-Platform File Association Unregistration (Cleanup)
// ============================================================================
bool UAlchemyInstallerLibrary::UnregisterFileAssociation(
	const FString& Extension,
	const FString& ProgId,
	const FString& TargetExecutablePath)
{
	if (Extension.IsEmpty() && ProgId.IsEmpty())
	{
		return false;
	}

	FString CleanExt = Extension.IsEmpty()
		? TEXT("")
		: (Extension.StartsWith(TEXT(".")) ? Extension.ToLower() : (TEXT(".") + Extension.ToLower()));

#if PLATFORM_WINDOWS
	bool bSuccess = true;

	if (!CleanExt.IsEmpty())
	{
		const FString ExtKey = FString::Printf(TEXT("Software\\Classes\\%s"), *CleanExt);
		bSuccess &= PlatformIntegrationInternal::DeleteRegistryTree(HKEY_CURRENT_USER, ExtKey);

		// Also remove Windows Explorer UserChoice override if present
		const FString ExplorerExtKey = FString::Printf(TEXT("Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\%s"), *CleanExt);
		PlatformIntegrationInternal::DeleteRegistryTree(HKEY_CURRENT_USER, ExplorerExtKey);
	}

	if (!ProgId.IsEmpty())
	{
		const FString ProgKey = FString::Printf(TEXT("Software\\Classes\\%s"), *ProgId);
		bSuccess &= PlatformIntegrationInternal::DeleteRegistryTree(HKEY_CURRENT_USER, ProgKey);
	}

	if (bSuccess)
	{
		PlatformIntegrationInternal::NotifyWindowsShellChange();
	}
	return bSuccess;

#elif PLATFORM_LINUX
	if (ProgId.IsEmpty())
	{
		return false;
	}

	bool bSuccess = true;
	const FString LowerProgId = ProgId.ToLower();

	// 1. Delete custom MIME XML definition and update user MIME database
	const FString UserMimeDir = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT(".local/share/mime"));
	const FString XmlPath = FPaths::Combine(UserMimeDir, TEXT("packages"), FString::Printf(TEXT("%s.xml"), *LowerProgId));
	if (FPaths::FileExists(XmlPath))
	{
		bSuccess &= IFileManager::Get().Delete(*XmlPath, false, true);
	}
	PlatformIntegrationInternal::RefreshLinuxMimeDatabase(UserMimeDir);

	// 2. Delete handler .desktop file, scrub mimeapps.list, and update desktop database
	const FString AppsDir = PlatformIntegrationInternal::GetLinuxApplicationsDir();
	const FString DesktopFileName = FString::Printf(TEXT("%s.desktop"), *LowerProgId);
	const FString DesktopFilePath = FPaths::Combine(AppsDir, DesktopFileName);
	if (FPaths::FileExists(DesktopFilePath))
	{
		bSuccess &= IFileManager::Get().Delete(*DesktopFilePath, false, true);
	}

	PlatformIntegrationInternal::RemoveDesktopEntryFromMimeAppsList(DesktopFileName);
	PlatformIntegrationInternal::RefreshLinuxDesktopDatabase(AppsDir);
	return bSuccess;

#elif PLATFORM_MAC
	if (TargetExecutablePath.IsEmpty())
	{
		return false;
	}

	const FString AppBundle = PlatformIntegrationInternal::ResolveMacAppBundlePath(TargetExecutablePath);
	const FString PlistPath = FPaths::Combine(AppBundle, TEXT("Contents/Info.plist"));
	if (FPaths::FileExists(PlistPath))
	{
		PlatformIntegrationInternal::RunPlistBuddy(PlistPath, TEXT("Delete :CFBundleDocumentTypes"));
	}

	PlatformIntegrationInternal::UnregisterMacLaunchServices(AppBundle);
	return true;

#else
	return false;
#endif
}

// ============================================================================
// 6. Cross-Platform Remove Desktop Shortcut (Cleanup)
// ============================================================================
bool UAlchemyInstallerLibrary::RemoveDesktopShortcut(const FString& ShortcutName)
{
	if (ShortcutName.IsEmpty())
	{
		return false;
	}

#if PLATFORM_WINDOWS
	wchar_t DesktopPath[MAX_PATH] = { 0 };
	if (FAILED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, DesktopPath)))
	{
		return false;
	}

	const FString LnkPath = FPaths::Combine(FString(DesktopPath), ShortcutName + TEXT(".lnk"));
	if (!FPaths::FileExists(LnkPath))
	{
		return true; // Already removed
	}

	return IFileManager::Get().Delete(*LnkPath, false, true);

#elif PLATFORM_LINUX
	const FString DesktopDir = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT("Desktop"));
	const FString DesktopFile = FPaths::Combine(DesktopDir, ShortcutName + TEXT(".desktop"));
	if (!FPaths::FileExists(DesktopFile))
	{
		return true; // Already removed
	}

	return IFileManager::Get().Delete(*DesktopFile, false, true);

#elif PLATFORM_MAC
	const FString DesktopDir = FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT("Desktop"));
	const FString AliasPath = FPaths::Combine(DesktopDir, ShortcutName);

	// Finder aliases behave as files (or symlinks/bookmarks) on disk; check both FileExists and DirectoryExists
	if (FPaths::FileExists(AliasPath))
	{
		return IFileManager::Get().Delete(*AliasPath, false, true);
	}
	if (FPaths::DirectoryExists(AliasPath))
	{
		return IFileManager::Get().DeleteDirectory(*AliasPath, false, true);
	}

	return true; // Already removed

#else
	return false;
#endif
}

// ============================================================================
// 7. Cross-Platform Prompt to Restart and then Restart
// ============================================================================
bool UAlchemyInstallerLibrary::PromptAndRestartApplication(
	const FString& DialogTitle,
	const FString& DialogMessage,
	const FString& ExtraLaunchArgs,
	bool bPreserveCurrentArgs)
{
	const EAppReturnType::Type Response = FPlatformMisc::MessageBoxExt(
		EAppMsgType::YesNo,
		*DialogMessage,
		*DialogTitle);

	if (Response != EAppReturnType::Yes)
	{
		return false;
	}

	FString CombinedArgs;
	if (bPreserveCurrentArgs)
	{
		//CombinedArgs = FCommandLine::GetOriginalForDemangling();
		CombinedArgs = FCommandLine::GetOriginal();
	}
	if (!ExtraLaunchArgs.IsEmpty())
	{
		CombinedArgs = CombinedArgs.IsEmpty() ? ExtraLaunchArgs : (CombinedArgs + TEXT(" ") + ExtraLaunchArgs);
	}

	const FString CurrentExe = FPlatformProcess::ExecutablePath();
	FProcHandle ProcHandle = FPlatformProcess::CreateProc(
		*CurrentExe,
		*CombinedArgs,
		true,   // bLaunchDetached
		false,  // bLaunchHidden
		false,  // bLaunchReallyHidden
		nullptr,
		0,
		*FPaths::GetPath(CurrentExe),
		nullptr);

	if (!ProcHandle.IsValid())
	{
		return false;
	}

	FPlatformProcess::CloseProc(ProcHandle);
	FPlatformMisc::RequestExit(false);
	return true;
}

// ============================================================================
// 8. Cross-Platform Launch Launcher
// ============================================================================
bool UAlchemyInstallerLibrary::LaunchExternalLauncher(
	const FString& LauncherPath,
	const FString& Arguments,
	bool bQuitCurrentApp)
{
	if (LauncherPath.IsEmpty())
	{
		return false;
	}

	FString FullLauncherPath = FPaths::ConvertRelativePathToFull(LauncherPath);
	FPaths::MakePlatformFilename(FullLauncherPath);

#if PLATFORM_MAC
	if (FullLauncherPath.EndsWith(TEXT(".app"), ESearchCase::IgnoreCase))
	{
		FString OpenArgs = Arguments.IsEmpty()
			? FString::Printf(TEXT("-n \"%s\""), *FullLauncherPath)
			: FString::Printf(TEXT("-n \"%s\" --args %s"), *FullLauncherPath, *Arguments);

		FProcHandle ProcHandle = FPlatformProcess::CreateProc(
			TEXT("/usr/bin/open"),
			*OpenArgs,
			true,
			false,
			false,
			nullptr,
			0,
			nullptr,
			nullptr);

		if (!ProcHandle.IsValid())
		{
			return false;
		}
		FPlatformProcess::CloseProc(ProcHandle);

		if (bQuitCurrentApp)
		{
			FPlatformMisc::RequestExit(false);
		}
		return true;
	}
#endif

#if PLATFORM_LINUX
	int32 ChmodCode = 0;
	FString OutStd, OutErr;
	FPlatformProcess::ExecProcess(TEXT("/bin/chmod"), *FString::Printf(TEXT("+x \"%s\""), *FullLauncherPath), &ChmodCode, &OutStd, &OutErr);
#endif

	const FString WorkingDir = FPaths::GetPath(FullLauncherPath);
	FProcHandle ProcHandle = FPlatformProcess::CreateProc(
		*FullLauncherPath,
		*Arguments,
		true,   // bLaunchDetached
		false,  // bLaunchHidden
		false,  // bLaunchReallyHidden
		nullptr,
		0,
		*WorkingDir,
		nullptr);

	if (!ProcHandle.IsValid())
	{
		return false;
	}

	FPlatformProcess::CloseProc(ProcHandle);

	if (bQuitCurrentApp)
	{
		FPlatformMisc::RequestExit(false);
	}
	return true;
}


