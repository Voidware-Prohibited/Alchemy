#pragma once

#include "CoreMinimal.h"
#include "EnumsPresentation.generated.h"

UENUM(BlueprintType)
enum class EAlchemyPresentationMode : uint8
{
	StandardUI          UMETA(DisplayName = "Standard Widget UI"),
	ProgressOnly        UMETA(DisplayName = "Simple Progress Window"),
	VideoPlaylist       UMETA(DisplayName = "Video Playlist"),
	Slideshow           UMETA(DisplayName = "Image Slideshow"),
	MiniGame            UMETA(DisplayName = "Interactive Mini-Game")
};