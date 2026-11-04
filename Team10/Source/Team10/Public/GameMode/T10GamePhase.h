#pragma once

#include "CoreMinimal.h"
#include "T10GamePhase.generated.h"

UENUM(BlueprintType)
enum class ET10GamePhase : uint8
{
    None            UMETA(DisplayName = "None"),
    Preparing       UMETA(DisplayName = "Preparing"),
    InWave          UMETA(DisplayName = "In Wave"),
    AugmentSelect   UMETA(DisplayName = "Augment Select"),
    Victory         UMETA(DisplayName = "Victory"),
    Defeat          UMETA(DisplayName = "Defeat")
};