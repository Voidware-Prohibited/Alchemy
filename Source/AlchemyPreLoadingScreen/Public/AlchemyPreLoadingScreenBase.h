#pragma once

#include "PreLoadScreenBase.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"

class ALCHEMYPRELOADINGSCREEN_API SAlchemyLoadingScreenWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAlchemyLoadingScreenWidget) {}
	SLATE_ARGUMENT(FString, WindowTitle)
	SLATE_ARGUMENT(FVector2d, WindowSize)
	SLATE_ARGUMENT(FString, TextTheme)
	SLATE_ARGUMENT(FString, WindowTheme)
	SLATE_ARGUMENT(FString, BackgroundImagePath)
	SLATE_ARGUMENT(FColor, ProgressBarColor)
	SLATE_ARGUMENT(bool, AllowMinimize)
	SLATE_ARGUMENT(bool, AlwaysOnTop)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedPtr<SWidget> MainWidget;
	FVector2D WindowSize = FVector2D(600.f, 250.f);
	FString WindowTitle = TEXT("Loading...");
	FString TextTheme = "Default";
	FString WindowTheme = "Default";
	FString BackgroundImagePath;
	FColor ProgressBarColor = {FColor(0.0f, 0.0f, 0.0f, 1.0f)};
	bool bAlwaysOnTop = true;
	bool bAllowMinimize = false;
	bool bIsLoadingFinished = false;
};

class ALCHEMYPRELOADINGSCREEN_API FAlchemyPreloadingScreenBase : public FPreLoadScreenBase
{
public:
	// Init the UI widgets
	virtual void Init() override;
    
	// Optional: Update logic
	virtual void RenderTick(FRHICommandListImmediate& RHICmdList, float DeltaTime) override;

	// Return the Slate widget
	virtual TSharedPtr<SWidget> GetWidget() override { return PreLoadWidget; }

	// Crucial: Set type to show it during startup
	virtual EPreLoadScreenTypes GetPreLoadScreenType() const override 
	{ 
		return EPreLoadScreenTypes::EarlyStartupScreen; 
	}

private:
	TSharedPtr<SWidget> PreLoadWidget;
	FVector2D WindowSize = FVector2D(600.f, 250.f);
	FString WindowTitle = TEXT("Loading...");
	FString TextTheme = "Default";
	FString WindowTheme = "Default";
	FString BackgroundImagePath;
	TStrongObjectPtr<UTexture2D> LoadedBgTexture;
	FSlateBrush BgBrush;
	FColor ProgressBarColor = {FColor(0.0f, 0.0f, 0.0f, 1.0f)};
	bool bAlwaysOnTop = true;
	bool bAllowMinimize = false;
	bool bIsLoadingFinished = false;
};
