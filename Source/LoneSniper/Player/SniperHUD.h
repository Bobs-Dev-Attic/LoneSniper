#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Ballistics/BallisticsSubsystem.h"
#include "SniperHUD.generated.h"

class ASniperCharacter;

/** Placeholder HUD: true-scale mil reticle and shooting data. Replace with UMG later. */
UCLASS()
class LONESNIPER_API ASniperHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleImpact(const FBulletImpact& Impact);

	void DrawScope(const ASniperCharacter& Sniper);
	void DrawDamage(const ASniperCharacter& Sniper);
	void DrawReadout(const ASniperCharacter& Sniper);

	FBulletImpact LastImpact;
	FString LastTarget;
	bool bHasImpact = false;
};
