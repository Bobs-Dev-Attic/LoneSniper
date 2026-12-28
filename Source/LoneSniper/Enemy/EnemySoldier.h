#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Ballistics/BallisticsSubsystem.h"
#include "EnemySoldier.generated.h"

class UEnemyAnimInstance;
class UEnemyCharacterData;
class UPointLightComponent;
class USniperAmmoData;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EEnemyState : uint8
{
	Patrol,
	Startled, // reaction time before running
	RunToCover,
	InCover,
	Shooting,
	Dead
};

enum class EHitZone : uint8
{
	Limb,
	Torso,
	Head
};

/**
 * Walks a patrol, runs to cover when a bullet lands nearby, then alternates between
 * hiding and shooting back. Moves in straight lines (no navigation mesh yet).
 */
UCLASS()
class LONESNIPER_API AEnemySoldier : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemySoldier();

	/** World positions. Without any patrol points the enemy stands still. */
	void SetRoute(const TArray<FVector>& PatrolPoints, const FVector& CoverPoint);

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;

	UFUNCTION(BlueprintPure, Category = "Enemy")
	EEnemyState GetState() const { return State; }

protected:
	virtual void BeginPlay() override;

	/** Empty: the enemies take turns through the looks in /Game/Enemies. Without any, a simple dummy is shown. */
	UPROPERTY(EditAnywhere, Category = "Enemy")
	TSoftObjectPtr<UEnemyCharacterData> Appearance;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	float Health = 100.f;

	/** Impacts closer than this alarm the enemy, metres. */
	UPROPERTY(EditAnywhere, Category = "Enemy")
	double AlarmRadius = 20.0;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	float CombatSeconds = 40.f; // since the last nearby impact

	/** Uses a 5.56 mm load when empty. */
	UPROPERTY(EditAnywhere, Category = "Enemy|Shooting")
	TObjectPtr<USniperAmmoData> Ammo;

	/** Spread (standard deviation) of the first shot, milliradians. */
	UPROPERTY(EditAnywhere, Category = "Enemy|Shooting")
	double FirstShotSpreadMils = 6.0;

	/** Best spread, reached by firing repeatedly at a player who stays put. */
	UPROPERTY(EditAnywhere, Category = "Enemy|Shooting")
	double BestSpreadMils = 1.2;

	/** Spread is multiplied by this after every shot. */
	UPROPERTY(EditAnywhere, Category = "Enemy|Shooting")
	double SpreadPerShot = 0.85;

	/** Shots before reloading in cover, if there is a clip for it. */
	UPROPERTY(EditAnywhere, Category = "Enemy|Shooting", meta = (ClampMin = "1"))
	int32 MagazineSize = 10;

	/** Push on the ragdoll, kg cm/s. A real bullet gives under 1000; more reads better. */
	UPROPERTY(EditAnywhere, Category = "Enemy")
	float HitImpulse = 3000.f;

private:
	UFUNCTION()
	void HandleImpact(const FBulletImpact& Impact);

	void ApplyAppearance();
	void SetState(EEnemyState NewState, float Seconds = 0.f);
	bool WalkTo(const FVector& Destination, float Speed);
	void Animate();
	void FaceThreat(float DeltaSeconds);
	void Hide();
	void StartShooting();
	bool CanSeeThreat() const;
	void Shoot();
	void HoldRifle(float DeltaSeconds);
	void HoldRifleInHands(bool bAiming, const FRotator& AimDirection, float DeltaSeconds);
	FVector GetFiringPoint() const;
	void Die(EHitZone Zone, const FVector& ShotDirection);
	void StopActing();
	void TakeBlast(float Damage, float Strength, const FVector& Origin);
	UAnimSequence* PickDeath(EHitZone Zone, const FVector& ShotDirection) const;
	void UpdateDeath();
	void GoLimp();
	EHitZone FindHitZone(const FHitResult& Hit, const FVector& Direction) const;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> DummyBody;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> DummyHead;

	/** +X is the muzzle and the origin is the wrist of the hand on the grip. */
	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	TObjectPtr<USceneComponent> Rifle;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> FlashMesh;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	TObjectPtr<UPointLightComponent> FlashLight;

	UPROPERTY(Transient)
	TObjectPtr<UEnemyCharacterData> Data;

	UPROPERTY(Transient)
	TObjectPtr<UEnemyAnimInstance> Animation;

	TArray<FVector> Patrol;
	FVector Cover = FVector::ZeroVector;
	TWeakObjectPtr<APawn> Threat;
	FVector LastThreatLocation = FVector::ZeroVector;
	EEnemyState State = EEnemyState::Patrol;
	float StateTimer = 0.f; // seconds left, where the state uses it
	float PauseTimer = 0.f;
	float SpeedScale = 1.f;
	float CombatTimer = 0.f;
	float FlashTimer = 0.f;
	bool bLimp = false; // dead and simulated
	bool bOnGround = false; // dead and landed
	float AimBlend = 0.f; // 0 carrying the rifle, 1 at the shoulder
	FRotator LastAim = FRotator::ZeroRotator;
	FName HeadBone;
	FName LeftHandBone;
	FName RightHandBone;
	double Spread = 0.0; // milliradians
	int32 PatrolIndex = 0;
	int32 ShotsLeft = 0; // before hiding again
	int32 Rounds = 0;
	bool bReloading = false;
	FQuat RifleInHand = FQuat::Identity; // while reloading
};
