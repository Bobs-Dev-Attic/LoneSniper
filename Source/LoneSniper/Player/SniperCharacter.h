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
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	const USniperRifleComponent* GetRifle() const { return Rifle; }
	const UCameraComponent* GetCamera() const { return Camera; }
	bool IsScoped() const { return bScoped; }
	float GetMagnification() const { return bScoped ? Magnification : 1.f; }
	/** 0..1 */
	float GetBreath() const { return Breath; }

protected:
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

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Mapping;

	float Magnification = 10.f;
	float Breath = 1.f;
	float SwayScale = 1.f;
	float SwayTime = 0.f;
	float Recoil = 0.f;
	bool bScoped = false;
	bool bHoldingBreath = false;
};
