#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RangeGameMode.generated.h"

/** Spawns the test range if the level has none. Use another game mode for real missions. */
UCLASS()
class LONESNIPER_API ARangeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARangeGameMode();

protected:
	virtual void StartPlay() override;
};
