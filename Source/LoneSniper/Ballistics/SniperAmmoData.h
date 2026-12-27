#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Ballistics/BallisticsCore.h"
#include "SniperAmmoData.generated.h"

/** One cartridge load. Defaults are a .308 Winchester 175 gr match round. */
UCLASS(BlueprintType)
class LONESNIPER_API USniperAmmoData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo")
	FText DisplayName = INVTEXT(".308 Win 175gr");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0.1"))
	double MassGrams = 11.34;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "1"))
	double DiameterMm = 7.82;

	/** m/s */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "50"))
	double MuzzleSpeed = 792.0;

	/** Shot-to-shot standard deviation, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0"))
	double MuzzleSpeedDeviation = 3.0;

	/** G7 ballistic coefficient. Do not enter a G1 value here: it is about twice as large. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0.01"))
	double G7BallisticCoefficient = 0.243;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0"))
	double DamagePerJoule = 0.05;

	Ballistics::Projectile ToProjectile() const
	{
		Ballistics::Projectile P;
		P.MassKg = MassGrams / 1000.0;
		P.DiameterM = DiameterMm / 1000.0;
		P.MuzzleSpeed = MuzzleSpeed;
		P.G7BC = G7BallisticCoefficient;
		return P;
	}
};
