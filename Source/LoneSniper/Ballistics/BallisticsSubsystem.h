#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Ballistics/BallisticsCore.h"
#include "BallisticsSubsystem.generated.h"

class USniperAmmoData;
struct FHitResult;

USTRUCT(BlueprintType)
struct FBulletImpact
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	FVector Normal = FVector::UpVector;

	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	TWeakObjectPtr<AActor> HitActor;

	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	TWeakObjectPtr<AActor> Shooter;

	/** Straight-line metres from the muzzle. */
	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	double RangeMetres = 0.0;

	/** m/s on arrival */
	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	double Speed = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	double EnergyJoules = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	double TimeOfFlight = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	bool bPenetrated = false;

	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	bool bRicocheted = false;

	/** From UBallisticPhysicalMaterial. */
	UPROPERTY(BlueprintReadOnly, Category = "Ballistics")
	FName Surface = TEXT("concrete");
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBulletImpact, const FBulletImpact&, Impact);

/** Speed in m/s. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBulletPass, const FVector&, Location, double, Speed);

/** Owns the weather and simulates every bullet in flight at a fixed time step. */
UCLASS()
class LONESNIPER_API UBallisticsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** SpeedScale multiplies the muzzle speed, for shot-to-shot variation. */
	void FireBullet(AActor* Shooter, const USniperAmmoData& Ammo, const FVector& Muzzle,
		const FVector& Direction, double SpeedScale = 1.0);

	/** Direction the air moves, m/s. */
	UFUNCTION(BlueprintCallable, Category = "Ballistics")
	void SetWind(FVector MetresPerSecond);

	UFUNCTION(BlueprintPure, Category = "Ballistics")
	FVector GetWind() const;

	/** Humidity is 0..1. */
	UFUNCTION(BlueprintCallable, Category = "Ballistics")
	void SetAtmosphere(double TemperatureC, double PressureHPa, double Humidity);

	const Ballistics::Environment& GetEnvironment() const { return Environment; }

	UPROPERTY(BlueprintAssignable, Category = "Ballistics")
	FOnBulletImpact OnBulletImpact;

	/** Someone else's bullet flew past the player; Location is its closest point. */
	UPROPERTY(BlueprintAssignable, Category = "Ballistics")
	FOnBulletPass OnBulletPass;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FBullet
	{
		Ballistics::Projectile Projectile;
		Ballistics::State State;
		TWeakObjectPtr<AActor> Shooter;
		FVector Muzzle = FVector::ZeroVector;
		double DamagePerJoule = 0.0;
		double PendingTime = 0.0;
		int32 Impacts = 0;
		bool bPassedPlayer = false;
	};

	/** Both return false once the bullet is finished. */
	bool Simulate(FBullet& Bullet);
	bool HandleHit(FBullet& Bullet, const FHitResult& Hit);
	void CheckPass(FBullet& Bullet, const FVector& Start, const FVector& End) const;

	TArray<FBullet> Bullets;
	Ballistics::Environment Environment;
};
