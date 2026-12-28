#include "Ballistics/BallisticsSubsystem.h"

#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Ballistics/SniperAmmoData.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "LoneSniper.h"

static TAutoConsoleVariable<int32> CVarDrawBallistics(
	TEXT("ls.DrawBallistics"), 0, TEXT("1 = draw bullet paths and impacts for 10 seconds."), ECVF_Cheat);

namespace
{
constexpr double CmPerMetre = 100.0;
constexpr double MaxFlightSeconds = 15.0;
constexpr double MinSpeed = 30.0;
constexpr double MaxSearchDepth = 2.0; // metres of material a bullet may cross
constexpr int32 MaxImpacts = 8;

FVector ToUnreal(const Ballistics::Vec3& V)
{
	return FVector(V.X, V.Y, V.Z);
}

Ballistics::Vec3 FromUnreal(const FVector& V)
{
	return {V.X, V.Y, V.Z};
}

Ballistics::Barrier GetBarrier(const FHitResult& Hit)
{
	Ballistics::Barrier Barrier;
	if (const UBallisticPhysicalMaterial* Material = Cast<UBallisticPhysicalMaterial>(Hit.PhysMaterial.Get()))
	{
		Barrier.StrengthPa = Material->BulletStrengthMPa * 1e6;
		Barrier.Density = Material->BulletDensity;
		Barrier.RicochetAngle = FMath::DegreesToRadians(Material->RicochetAngleDegrees);
		Barrier.RicochetEnergy = Material->RicochetEnergy;
	}
	return Barrier;
}
}

void UBallisticsSubsystem::FireBullet(AActor* Shooter, const USniperAmmoData& Ammo, const FVector& Muzzle,
	const FVector& Direction, double SpeedScale)
{
	FBullet& Bullet = Bullets.AddDefaulted_GetRef();
	Bullet.Projectile = Ammo.ToProjectile();
	Bullet.State.Position = FromUnreal(Muzzle / CmPerMetre);
	Bullet.State.Velocity = FromUnreal(Direction.GetSafeNormal() * Ammo.MuzzleSpeed * SpeedScale);
	Bullet.Shooter = Shooter;
	Bullet.Muzzle = Muzzle;
	Bullet.DamagePerJoule = Ammo.DamagePerJoule;
}

void UBallisticsSubsystem::SetWind(FVector MetresPerSecond)
{
	Environment.Wind = FromUnreal(MetresPerSecond);
}

FVector UBallisticsSubsystem::GetWind() const
{
	return ToUnreal(Environment.Wind);
}

void UBallisticsSubsystem::SetAtmosphere(double TemperatureC, double PressureHPa, double Humidity)
{
	Environment.TemperatureC = TemperatureC;
	Environment.PressureHPa = PressureHPa;
	Environment.Humidity = FMath::Clamp(Humidity, 0.0, 1.0);
}

void UBallisticsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Damage handlers may fire new bullets and reallocate the array, so each
	// bullet is simulated as a local copy.
	for (int32 Index = Bullets.Num() - 1; Index >= 0; --Index)
	{
		FBullet Bullet = Bullets[Index];
		Bullet.PendingTime += DeltaTime;
		if (Simulate(Bullet))
		{
			Bullets[Index] = Bullet;
		}
		else
		{
			Bullets.RemoveAtSwap(Index);
		}
	}
}

bool UBallisticsSubsystem::Simulate(FBullet& Bullet)
{
	const UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Bullet), /*bTraceComplex*/ false, Bullet.Shooter.Get());
	Params.bReturnPhysicalMaterial = true;

	const double Step = Ballistics::StepSeconds;
	while (Bullet.PendingTime >= Step)
	{
		const Ballistics::Flight Flight(Bullet.Projectile, Environment);
		const Ballistics::State Next = Flight.Step(Bullet.State, Step);
		const FVector Start = ToUnreal(Bullet.State.Position) * CmPerMetre;
		const FVector End = ToUnreal(Next.Position) * CmPerMetre;

		FHitResult Hit;
		const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Bullet, Params);

#if ENABLE_DRAW_DEBUG
		if (CVarDrawBallistics.GetValueOnGameThread() != 0)
		{
			DrawDebugLine(World, Start, bHit ? Hit.ImpactPoint : End, FColor::Orange, false, 10.f, 0, 1.f);
			if (bHit)
			{
				DrawDebugPoint(World, Hit.ImpactPoint, 8.f, FColor::Red, false, 10.f);
			}
		}
#endif

		CheckPass(Bullet, Start, bHit ? Hit.ImpactPoint : End);
		if (bHit)
		{
			// Only the time up to the impact is used; the rest stays pending.
			const double Used = Step * Hit.Time;
			Bullet.State = Flight.Step(Bullet.State, Used);
			Bullet.State.Position = FromUnreal(Hit.ImpactPoint / CmPerMetre);
			Bullet.PendingTime -= Used;
			if (!HandleHit(Bullet, Hit))
			{
				return false;
			}
		}
		else
		{
			Bullet.State = Next;
			Bullet.PendingTime -= Step;
		}

		if (Bullet.State.Time > MaxFlightSeconds || Bullet.State.Velocity.Length() < MinSpeed)
		{
			return false;
		}
	}
	return true;
}

void UBallisticsSubsystem::CheckPass(FBullet& Bullet, const FVector& Start, const FVector& End) const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (Bullet.bPassedPlayer || !Pawn || Bullet.Shooter.Get() == Pawn)
	{
		return;
	}
	const FVector Eye = Pawn->GetPawnViewLocation();
	const FVector Path = End - Start;
	if (((Eye - Start) | Path) > 0.0 && ((Eye - End) | Path) <= 0.0)
	{
		Bullet.bPassedPlayer = true;
		OnBulletPass.Broadcast(FMath::ClosestPointOnSegment(Eye, Start, End), Bullet.State.Velocity.Length());
	}
}

bool UBallisticsSubsystem::HandleHit(FBullet& Bullet, const FHitResult& Hit)
{
	const Ballistics::Barrier Barrier = GetBarrier(Hit);
	const double Speed = Bullet.State.Velocity.Length();
	const FVector Direction = ToUnreal(Bullet.State.Velocity).GetSafeNormal();
	const double EntryEnergy = 0.5 * Bullet.Projectile.MassKg * Speed * Speed;

	FBulletImpact Impact;
	Impact.Location = Hit.ImpactPoint;
	Impact.Normal = Hit.ImpactNormal;
	Impact.HitActor = Hit.GetActor();
	Impact.Shooter = Bullet.Shooter;
	Impact.RangeMetres = FVector::Dist(Bullet.Muzzle, Hit.ImpactPoint) / CmPerMetre;
	Impact.Speed = Speed;
	Impact.EnergyJoules = EntryEnergy;
	Impact.TimeOfFlight = Bullet.State.Time;
	if (const UBallisticPhysicalMaterial* Material = Cast<UBallisticPhysicalMaterial>(Hit.PhysMaterial.Get()))
	{
		Impact.Surface = Material->Surface;
	}

	double ExitSpeed = 0.0;
	Ballistics::Vec3 Deflected;
	if (Ballistics::Ricochet(Bullet.State.Velocity, FromUnreal(Hit.ImpactNormal), Barrier, Deflected))
	{
		Impact.bRicocheted = true;
		Bullet.State.Velocity = Deflected;
		Bullet.State.Position = FromUnreal((Hit.ImpactPoint + Hit.ImpactNormal * 0.1) / CmPerMetre);
		ExitSpeed = Deflected.Length();
	}
	else if (UPrimitiveComponent* Component = Hit.GetComponent();
		Component && !Component->IsA<ULandscapeHeightfieldCollisionComponent>()) // which is only a surface; bullets stop in it
	{
		// Trace back towards the entry from the deepest point the bullet could reach.
		// If that point is still inside the object, the bullet stops there. Gaps
		// inside a single component count as solid.
		const double Depth =
			FMath::Min(Ballistics::MaxPenetration(Bullet.Projectile, Barrier, Speed), MaxSearchDepth) * CmPerMetre;
		const FVector Deepest = Hit.ImpactPoint + Direction * (Depth + 0.1);
		FHitResult Back;
		const FCollisionQueryParams BackParams(SCENE_QUERY_STAT(BulletExit), false);
		if (Component->LineTraceComponent(Back, Deepest, Hit.ImpactPoint, BackParams) 
			&& !Back.bStartPenetrating && Back.Time > 0.f)
		{
			const double Thickness = FVector::Dist(Hit.ImpactPoint, Back.ImpactPoint) / CmPerMetre;
			ExitSpeed = Ballistics::ExitSpeed(Bullet.Projectile, Barrier, Speed, Thickness);
			if (ExitSpeed > 0.0)
			{
				Impact.bPenetrated = true;
				Bullet.State.Velocity = FromUnreal(Direction * ExitSpeed);
				Bullet.State.Position = FromUnreal((Back.ImpactPoint + Direction * 0.1) / CmPerMetre);
			}
		}
	}

	if (Impact.bRicocheted || Impact.bPenetrated)
	{
		// A deformed, tumbling bullet has far more drag.
		Bullet.Projectile.G7BC *= 0.5;
	}

	if (AActor* Target = Hit.GetActor())
	{
		// Damage comes from the energy left in the target, not the energy on arrival.
		const double Deposited = EntryEnergy - 0.5 * Bullet.Projectile.MassKg * ExitSpeed * ExitSpeed;
		APawn* Pawn = Cast<APawn>(Bullet.Shooter.Get());
		UGameplayStatics::ApplyPointDamage(Target, static_cast<float>(Deposited * Bullet.DamagePerJoule), Direction,
			Hit, Pawn ? Pawn->GetController() : nullptr, Bullet.Shooter.Get(), nullptr);
	}
	OnBulletImpact.Broadcast(Impact);

	return ExitSpeed > 0.0 && ++Bullet.Impacts < MaxImpacts;
}

TStatId UBallisticsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBallisticsSubsystem, STATGROUP_Tickables);
}

bool UBallisticsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
