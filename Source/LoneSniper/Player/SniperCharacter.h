#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SniperCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class USniperRifleComponent;
struct FInputActionValue;

/** First-person sniper. Input is built in code so the project runs without any assets. */
UCLASS()
class LONESNIPER_API ASniperCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASniperCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual FVector GetPawnViewLocation() const override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	const USniperRifleComponent* GetRifle() const { return Rifle; }
	const UCameraComponent* GetCamera() const { return Camera; }
	bool IsScoped() const { return bScoped; }
	float GetMagnification() const { return bScoped ? Magnification : 1.f; }
	/** 0..1 */
	float GetBreath() const { return Breath; }
	float GetHealth() const { return Health; }
	bool IsDead() const { return Health <= 0.f; }
	float GetSecondsSinceHit() const;
	const FVector& GetLastAttackerLocation() const { return LastAttackerLocation; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sniper")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sniper")
	TObjectPtr<USniperRifleComponent> Rifle;

	UPROPERTY(EditAnywhere, Category = "Sniper|Scope")
	float HipFieldOfView = 90.f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Scope")
	float MinMagnification = 5.f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Scope")
	float MaxMagnification = 25.f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Handling")
	float LookSensitivity = 0.4f;

	/** Sway amplitude in milliradians. */
	UPROPERTY(EditAnywhere, Category = "Sniper|Handling")
	float StandingSwayMils = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Handling")
	float CrouchedSwayMils = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Handling")
	float BreathHoldSeconds = 6.f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Handling")
	float RecoilDegrees = 1.2f;

	/** Scales bullet damage; at 0.9 an enemy rifle needs about three hits at 150 m. */
	UPROPERTY(EditAnywhere, Category = "Sniper|Health")
	float DamageTaken = 0.9f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Health")
	float RecoveryDelay = 6.f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Health")
	float RecoveryPerSecond = 15.f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Health")
	float RestartDelay = 4.f;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void Zoom(const FInputActionValue& Value);
	void Elevation(const FInputActionValue& Value);
	void Windage(const FInputActionValue& Value);
	void ChangeZero(const FInputActionValue& Value);
	void Fire();
	void StartScope();
	void StopScope();
	void StartHoldBreath();
	void StopHoldBreath();
	void Reload();
	void ToggleCrouch();
	void RestartAfterDeath();

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Mapping;

	FVector LastAttackerLocation = FVector::ZeroVector;
	FTimerHandle RestartTimer;
	double LastHitTime = -1000.0;
	float Health = 100.f;
	float Magnification = 10.f;
	float Breath = 1.f;
	float SwayScale = 1.f;
	float SwayTime = 0.f;
	float Recoil = 0.f;
	bool bScoped = false;
	bool bHoldingBreath = false;
};
