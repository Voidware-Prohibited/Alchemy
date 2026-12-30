// MIT

#include "AlchemyPreLoadingScreenBase.h"

void SAlchemyLoadingScreenWidget::Construct(const FArguments& InArgs)
{
	FString TitleVal = TEXT("Default Title");
	FString ImageVal = TEXT("");

	// Read custom settings from DefaultGame.Ini or a custom config file
	if (GConfig)
	{
		GConfig->GetString(TEXT("/Script/AlchemyPreLoadingScreen.PreLoadingScreenSettings"), TEXT("WindowTitle"), TitleVal, GGameIni);
		GConfig->GetString(TEXT("/Script/AlchemyPreLoadingScreen.PreLoadingScreenSettings"), TEXT("BackgroundImagePath"), ImageVal, GGameIni);
	}
	
	MainWidget = SNew(SBox)
		.WidthOverride(WindowSize.X)
		.HeightOverride(WindowSize.Y)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(FText::FromString(WindowTitle))
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				// SNew(SImage)
				SNew(SBox)
				// Note: Image resource needs a valid early-loaded Slate brush handle or loaded texture
			]
	];
}

void FAlchemyPreloadingScreenBase::Init()
{
	// Read from config here if needed.
	// EarlyStartupScreen - use GConfig to read raw values.
	// EngineLoadingScreen - UObjects like UDeveloperSettings may be used.

	// Create your Slate widget
	// PreLoadWidget = SNew(SAlchemyLoadingScreenWidget);

	// Simple Loading Screen
	// PreLoadWidget = SNew(SOverlay)
	// 	+ SOverlay::Slot()
	// 	.HAlign(HAlign_Fill)
	// 	.VAlign(VAlign_Fill)
	// 	[
	// 		SNew(SImage).ColorAndOpacity(FLinearColor::Black) // Background
	// 	]
	// 	+ SOverlay::Slot()
	// 	.HAlign(HAlign_Center)
	// 	.VAlign(VAlign_Center)
	// 	[
	// 		SNew(STextBlock)
	// 		.ColorAndOpacity(FLinearColor::White)
	// 		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 40))
	// 		.Text(NSLOCTEXT("Game", "Loading", "LOADING..."))
	// 	];
	
	FString TitleVal = TEXT("Default Title");
	FVector2D WindowSizeVal = {600.0f, 250.0f};
	FString ImageVal = TEXT("/Game/UI/T_LoadingBg.T_LoadingBg");
	
	// Attempt to load override texture from mounted theme .pak; fall back to built-in default
	UTexture2D* BgTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Installer/Overrides/T_PreloadBG.T_PreloadBG"));
	if (!BgTex)
	{
		BgTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Installer/Defaults/T_DefaultPreloadBG.T_DefaultPreloadBG"));
	}

	if (BgTex)
	{
		// Prevent GC from collecting the texture during PreLoading phase
		LoadedBgTexture.Reset(BgTex);
		BgBrush.SetResourceObject(BgTex);
		BgBrush.ImageSize = FVector2D(BgTex->GetSizeX(), BgTex->GetSizeY());
	}

	// Read custom settings from DefaultGame.Ini or a custom config file
	if (GConfig)
	{
		GConfig->GetVector2D(TEXT("/Script/AlchemyPreLoadingScreen.PreLoadingScreenSettings"), TEXT("WindowSize"), WindowSizeVal, GGameIni);
		GConfig->GetString(TEXT("/Script/AlchemyPreLoadingScreen.PreLoadingScreenSettings"), TEXT("WindowTitle"), TitleVal, GGameIni);
		GConfig->GetString(TEXT("/Script/AlchemyPreLoadingScreen.PreLoadingScreenSettings"), TEXT("BackgroundImagePath"), ImageVal, GGameIni);
	}

	// PreLoadWidget = SNew(SAlchemyLoadingScreenWidget)
	// 	.TitleText(TitleVal)
	// 	.ImagePath(ImageVal);

	PreLoadWidget = SNew(SBox)
		.WidthOverride(WindowSize.X)
		.HeightOverride(WindowSize.Y)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(FText::FromString(WindowTitle))
				.ColorAndOpacity(FLinearColor::White)
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SImage)
				.Image(&BgBrush)
				// SNew(SBox)
				// Note: Image resource needs a valid early-loaded Slate brush handle or loaded texture
			]
	];
}

void FAlchemyPreloadingScreenBase::RenderTick(FRHICommandListImmediate& RHICmdList, float DeltaTime)
{
	// This is executed on the render thread. Use it to animate the widget if desired.
	FPreLoadScreenBase::RenderTick(RHICmdList, DeltaTime);
}