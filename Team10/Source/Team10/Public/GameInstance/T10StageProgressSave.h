#pragma once

#include "GameFramework/SaveGame.h"
#include "T10StageProgressSave.generated.h"

UCLASS()
class UT10StageProgressSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	TMap<FName, int32> BestStars;
};
