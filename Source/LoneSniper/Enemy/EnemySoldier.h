#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Ballistics/BallisticsSubsystem.h"
#include "EnemySoldier.generated.h"

class UBallisticPhysicalMaterial;
class UEnemyAnimInstance;
class UEnemyCharacterData;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EEnemyState : uint8
{
	Patrol,
	Startled, // reaction time before running
	RunToCover,
	InCover,
	Dead
};

enum class EHitZone : uint8
{
	Limb,
	Torso,
	Head
};

/**
 * Walks a patrol, runs to cover when a bullet lands nearby and ragdolls when killed.
 * Moves in straight lines (no navigation mesh yet) and does not shoot back.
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

	/** A simple dummy is shown while this asset does not exist. */
	UPROPERTY(EditAnywhere, Category = "Enemy")
	TSoftObjectPtr<UEnemyCharacterData> Appearance;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	float Health = 100.f;

	/** Impacts closer than this alarm the enemy, metres. */
	UPROPERTY(EditAnywhere, Category = "Enemy")
	double AlarmRadius = 20.0;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	float CoverSeconds = 20.f;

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
	void Die();
	EHitZone FindHitZone(const FHitResult& Hit, const FVector& Direction) const;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> DummyBody;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> DummyHead;

	UPROPERTY(Transient)
	TObjectPtr<UEnemyCharacterData> Data;

	UPROPERTY(Transient)
	TObjectPtr<UEnemyAnimInstance> Animation;

	TArray<FVector> Patrol;
	FVector Cover = FVector::ZeroVector;
	FVector Threat = FVector::ZeroVector;
	EEnemyState State = EEnemyState::Patrol;
	float StateTimer = 0.f; // seconds left, where the state uses it
	float PauseTimer = 0.f;
	float SpeedScale = 1.f;
	int32 PatrolIndex = 0;
};
