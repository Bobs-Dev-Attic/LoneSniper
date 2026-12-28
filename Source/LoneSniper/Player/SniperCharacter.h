#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SniperCharacter.generated.h"

class UCameraComponent;
class UEnemyAnimInstance;
class UInputAction;
class UInputMappingContext;
class UPlayerCharacterData;
class UStaticMesh;
class UStaticMeshComponent;
class USniperRifleComponent;
struct FInputActionValue;

/**
 * Sniper seen over the shoulder, and in first person through the scope. The rifle always
 * points along the eye line; the shoulder camera turns towards whatever that line meets,
 * so the crosshair and the scope agree. Input is built in code so no assets are needed.
 */
UCLASS()
class LONESNIPER_API ASniperCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASniperCharacter();

	virtual void Tick(float DeltaSeconds) override;
	/** The eyes, not the camera: enemies look and aim here. */
	virtual FVector GetPawnViewLocation() const override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	const USniperRifleComponent* GetRifle() const { return Rifle; }
	const UCameraComponent* GetCamera() const { return Camera; }
	/** True once the camera has reached the eyepiece. */
	bool IsScoped() const { return ScopeBlend >= 1.f; }
	float GetMagnification() const { return IsScoped() ? Magnification : 1.f; }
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

	/** Turned to the sight line; the origin is the eye. */
	UPROPERTY(VisibleAnywhere, Category = "Sniper")
	TObjectPtr<USceneComponent> RiflePivot;

	/** Placeholder torso and legs, squashed when crouched. */
	UPROPERTY(VisibleAnywhere, Category = "Sniper")
	TObjectPtr<USceneComponent> BodyPivot;

	/** The placeholder body is shown while this asset does not exist. */
	UPROPERTY(EditAnywhere, Category = "Sniper")
	TSoftObjectPtr<UPlayerCharacterData> Appearance;

	/** Shoulder camera, relative to the eyes: back, right, up (cm). */
	UPROPERTY(EditAnywhere, Category = "Sniper|Camera")
	FVector ShoulderOffset = FVector(-220.0, 60.0, 15.0);

	/** Time for the camera to move between the shoulder and the eyepiece. */
	UPROPERTY(EditAnywhere, Category = "Sniper|Camera", meta = (ClampMin = "0.01"))
	float ScopeInSeconds = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Scope")
	float HipFieldOfView = 90.f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Scope")
	float MinMagnification = 5.f;

	UPROPERTY(EditAnywhere, Category = "Sniper|Scope")
	float MaxMagnification = 25.f;

	/** cm/s; forwards and sideways use the movement component's MaxWalkSpeed. */
	UPROPERTY(EditAnywhere, Category = "Sniper|Handling")
	float BackwardSpeed = 180.f;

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
	void AddPart(const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Shape, const FVector& Centre,
		const FVector& SizeMetres, const FRotator& Rotation = FRotator::ZeroRotator);
	void UpdateCamera(float DeltaSeconds);
	void ApplyAppearance();
	void UpdateBody(float DeltaSeconds);
	void PlaySound(const TCHAR* Id, float DelaySeconds = 0.f) const;
	void UpdateSounds(float DeltaSeconds, bool bSteady);

	UPROPERTY(Transient)
	TObjectPtr<UPlayerCharacterData> Data;

	UPROPERTY(Transient)
	TObjectPtr<UEnemyAnimInstance> Animation;

	FName HeadBone;
	FName HipsBone;
	FName SpineBone;
	FName HandBones[2]; // left, right
	FName FootBones[2];
	float HipDrop = 0.f;
	FQuat RifleInHand = FQuat::Identity; // while reloading

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BodyParts;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Mapping;

	FVector LastAttackerLocation = FVector::ZeroVector;
	FRotator SightRotation = FRotator::ZeroRotator; // with sway and recoil
	FTimerHandle RestartTimer;
	double LastHitTime = -1000.0;
	float Health = 100.f;
	float Magnification = 10.f;
	float Breath = 1.f;
	float SwayScale = 1.f;
	float SwayTime = 0.f;
	float Recoil = 0.f;
	float ScopeBlend = 0.f; // 0 at the shoulder, 1 at the eyepiece
	float InverseAimDistance = 0.f; // 1/cm
	bool bScoped = false; // the button is held
	bool bHoldingBreath = false;
	bool bWasSteady = false;
	float SinceStep = 0.f; // cm
	int32 Steps = 0;
	double LastZoomSound = -1000.0;
};
