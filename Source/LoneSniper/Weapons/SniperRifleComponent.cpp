#include "Weapons/SniperRifleComponent.h"

#include "Ballistics/BallisticsCore.h"
#include "Ballistics/BallisticsSubsystem.h"
#include "Ballistics/SniperAmmoData.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
/** Normally distributed random number (Box-Muller). */
double RandomNormal()
{
	const double U = 1.0 - FMath::FRand() * 0.999999;
	return FMath::Sqrt(-2.0 * FMath::Loge(U)) * FMath::Cos(2.0 * Ballistics::Pi * FMath::FRand());
}
}

void USniperRifleComponent::BeginPlay()
{
	Super::BeginPlay();
	Rounds = MagazineSize;
	SetZeroRange(ZeroRange);
}

const USniperAmmoData& USniperRifleComponent::GetAmmo() const
{
	return Ammo ? *Ammo : *GetDefault<USniperAmmoData>();
}

bool USniperRifleComponent::Fire(const FVector& SightLocation, const FRotator& SightRotation)
{
	UWorld* World = GetWorld();
	UBallisticsSubsystem* Subsystem = World->GetSubsystem<UBallisticsSubsystem>();
	if (!Subsystem || bReloading || Rounds <= 0 || World->GetTimeSeconds() < NextFireTime)
	{
		return false;
	}
	--Rounds;
	NextFireTime = World->GetTimeSeconds() + BoltSeconds;

	const USniperAmmoData& Load = GetAmmo();
	const double Spread = FMath::DegreesToRadians(SpreadMoa / 60.0);
	const double Pitch = ZeroElevation + GetElevationMils() / 1000.0 + RandomNormal() * Spread;
	const double Yaw = GetWindageMils() / 1000.0 + RandomNormal() * Spread;

	// Adjustments are relative to the scope, so a tilted or inclined rifle behaves correctly.
	const FQuat Sight = SightRotation.Quaternion();
	const FRotator Offset(FMath::RadiansToDegrees(Pitch), FMath::RadiansToDegrees(Yaw), 0.0);
	const FVector Direction = Sight.RotateVector(Offset.Vector());
	const FVector Muzzle = SightLocation - Sight.GetUpVector() * SightHeightCm;
	const double SpeedScale = 1.0 + RandomNormal() * Load.MuzzleSpeedDeviation / Load.MuzzleSpeed;

	Subsystem->FireBullet(GetOwner(), Load, Muzzle, Direction, SpeedScale);
	return true;
}

void USniperRifleComponent::Reload()
{
	if (!bReloading && Rounds < MagazineSize)
	{
		bReloading = true;
		GetWorld()->GetTimerManager().SetTimer(
			ReloadTimer, this, &USniperRifleComponent::FinishReload, ReloadSeconds, false);
	}
}

void USniperRifleComponent::FinishReload()
{
	Rounds = MagazineSize;
	bReloading = false;
}

void USniperRifleComponent::AdjustTurrets(int32 ElevationClicks, int32 WindageClicks)
{
	ElevationClickCount += ElevationClicks;
	WindageClickCount += WindageClicks;
}

void USniperRifleComponent::SetZeroRange(double Metres)
{
	double Elevation = 0.0;
	if (Metres >= 25.0 && Ballistics::SolveZero(GetAmmo().ToProjectile(), Ballistics::Environment(),
			SightHeightCm / 100.0, Metres, Elevation))
	{
		ZeroRange = Metres;
		ZeroElevation = Elevation;
	}
}
