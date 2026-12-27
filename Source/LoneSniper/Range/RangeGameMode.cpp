#include "Range/RangeGameMode.h"

#include "Engine/World.h"
#include "Player/SniperCharacter.h"
#include "Player/SniperHUD.h"
#include "Range/ShootingRange.h"

ARangeGameMode::ARangeGameMode()
{
	DefaultPawnClass = ASniperCharacter::StaticClass();
	HUDClass = ASniperHUD::StaticClass();
}

void ARangeGameMode::StartPlay()
{
	Super::StartPlay();
	GetWorld()->SpawnActor<AShootingRange>();
}
