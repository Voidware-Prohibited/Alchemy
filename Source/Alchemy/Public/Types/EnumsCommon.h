#pragma once

#include "CoreMinimal.h"
#include "EnumsCommon.generated.h"

UENUM(BlueprintType)
enum class EAlchemyInstallPhase : uint8
{
	PreLoading          UMETA(DisplayName = "1. PreLoading & Theme Pak"),
	Loading             UMETA(DisplayName = "2. Initial Loading"),
	Home                UMETA(DisplayName = "3. Home / Configuration"),
	InstallPrereqs      UMETA(DisplayName = "4. Install Prerequisites"),
	InstallPaks         UMETA(DisplayName = "5. Install Game Pak(s)"),
	Finalize            UMETA(DisplayName = "6. Finalize & Shortcuts")
};