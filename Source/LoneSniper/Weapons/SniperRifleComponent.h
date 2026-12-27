#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SniperRifleComponent.generated.h"

class USniperAmmoData;

/** Bolt-action rifle: magazine, bolt timing, zero and scope turrets. */
UCLASS(ClassGroup = "Weapons", meta = (BlueprintSpawnableComponent))
class LONESNIPER_API USniperRifleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Uses the default .308 load when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rifle")
	TObjectPtr<USniperAmmoData> Ammo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rifle", meta = (ClampMin = "1"))
	int32 MagazineSize = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rifle", meta = (ClampMin = "0"))
	float BoltSeconds = 1.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rifle", meta = (ClampMin = "0.1"))
	float ReloadSeconds = 3.0f;

	/** Height of the scope above the bore, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rifle", meta = (ClampMin = "0"))
	double SightHeightCm = 5.0;

	/** Standard deviation of the rifle's own spread, minutes of angle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rifle", meta = (ClampMin = "0"))
	double SpreadMoa = 0.2;

	/** Turret adjustment per click, milliradians. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rifle", meta = (ClampMin = "0.01"))
	double ClickMils = 0.1;

	/** Fires along the given sight line. Returns false if the rifle is not ready. */
	bool Fire(const FVector& SightLocation, const FRotator& SightRotation);

	UFUNCTION(BlueprintCallable, Category = "Rifle")
	void Reload();

	/** Positive moves the impact up / right. */
	UFUNCTION(BlueprintCallable, Category = "Rifle")
	void AdjustTurrets(int32 ElevationClicks, int32 WindageClicks);

	/** Re-zeroes for standard air (15 C, 1013 hPa, no wind). Ignored if the ammo cannot reach. */
	UFUNCTION(BlueprintCallable, Category = "Rifle")
	void SetZeroRange(double Metres);

	double GetZeroRange() const { return ZeroRange; }
	double GetElevationMils() const { return ElevationClickCount * ClickMils; }
	double GetWindageMils() const { return WindageClickCount * ClickMils; }
	int32 GetRounds() const { return Rounds; }
	bool IsReloading() const { return bReloading; }
	const USniperAmmoData& GetAmmo() const;

protected:
	virtual void BeginPlay() override;

private:
	void FinishReload();

	double ZeroRange = 100.0;
	double ZeroElevation = 0.0; // radians
	double NextFireTime = 0.0;
	int32 ElevationClickCount = 0;
	int32 WindageClickCount = 0;
	int32 Rounds = 0;
	bool bReloading = false;
	FTimerHandle ReloadTimer;
};
