#include "Player/SniperCharacter.h"

#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "TimerManager.h"
#include "Weapons/SniperRifleComponent.h"

namespace
{
constexpr double EyeBelowTop = 14.0; // cm from the top of the capsule
}

ASniperCharacter::ASniperCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Tick() places the camera itself, to add sway and recoil to the control rotation.
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.0, 0.0, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - EyeBelowTop));
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(HipFieldOfView);

	Rifle = CreateDefaultSubobject<USniperRifleComponent>(TEXT("Rifle"));

	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(60.f);
	GetCharacterMovement()->MaxWalkSpeed = 350.f;
	GetCharacterMovement()->MaxWalkSpeedCrouched = 150.f;
}

void ASniperCharacter::BeginPlay()
{
	Super::BeginPlay();
	GetCapsuleComponent()->SetPhysMaterialOverride(UBallisticPhysicalMaterial::MakeFlesh(this));
}

FVector ASniperCharacter::GetPawnViewLocation() const
{
	return Camera->GetComponentLocation();
}

float ASniperCharacter::GetSecondsSinceHit() const
{
	return static_cast<float>(GetWorld()->GetTimeSeconds() - LastHitTime);
}

float ASniperCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	if (IsDead())
	{
		return 0.f;
	}
	const float Applied = Super::TakeDamage(Damage * DamageTaken, Event, EventInstigator, Causer);
	Health = FMath::Max(0.f, Health - Applied);
	LastHitTime = GetWorld()->GetTimeSeconds();
	if (Causer)
	{
		LastAttackerLocation = Causer->GetActorLocation();
	}
	Recoil += 0.8f; // flinch

	if (IsDead())
	{
		bScoped = false;
		bHoldingBreath = false;
		DisableInput(Cast<APlayerController>(GetController()));
		GetCharacterMovement()->DisableMovement();
		GetWorldTimerManager().SetTimer(RestartTimer, this, &ASniperCharacter::RestartAfterDeath, RestartDelay, false);
	}
	return Applied;
}

void ASniperCharacter::RestartAfterDeath()
{
	if (APlayerController* Player = Cast<APlayerController>(GetController()))
	{
		Player->RestartLevel();
	}
}

void ASniperCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const bool bSteady = bHoldingBreath && bScoped && Breath > 0.f;
	Breath = FMath::Clamp(Breath + (bSteady ? -DeltaSeconds : DeltaSeconds * 0.5f) / BreathHoldSeconds, 0.f, 1.f);
	if (Breath <= 0.f)
	{
		bHoldingBreath = false; // out of air: the key must be pressed again
	}

	if (!IsDead() && GetSecondsSinceHit() > RecoveryDelay)
	{
		Health = FMath::Min(100.f, Health + RecoveryPerSecond * DeltaSeconds);
	}

	// Keeps the eyes inside the capsule when crouched, where bullets can hit.
	Camera->SetRelativeLocation(FVector(0.0, 0.0, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - EyeBelowTop));

	const float Stance = GetCharacterMovement()->IsCrouching() ? CrouchedSwayMils : StandingSwayMils;
	const float Moving = GetVelocity().SizeSquared2D() > 100.f ? 3.f : 1.f;
	SwayScale = FMath::FInterpTo(SwayScale, Stance * Moving * (bSteady ? 0.1f : 1.f), DeltaSeconds, 5.f);
	SwayTime += DeltaSeconds;
	Recoil = FMath::FInterpTo(Recoil, 0.f, DeltaSeconds, 6.f);

	// Slow breathing plus a faster tremor; the frequencies never line up into a visible loop.
	const float MilsToDegrees = 0.0572958f;
	const float SwayPitch = FMath::Sin(SwayTime * 1.7f) * 0.8f + FMath::Sin(SwayTime * 5.3f) * 0.15f;
	const float SwayYaw = FMath::Sin(SwayTime * 1.1f) * 0.6f + FMath::Sin(SwayTime * 4.1f) * 0.15f;

	FRotator View = GetControlRotation();
	View.Pitch += SwayPitch * SwayScale * MilsToDegrees + Recoil;
	View.Yaw += SwayYaw * SwayScale * MilsToDegrees;
	Camera->SetWorldRotation(View);

	// Scope zoom narrows the main camera, which avoids rendering the scene twice.
	const float HalfFov = FMath::DegreesToRadians(HipFieldOfView * 0.5f);
	const float TargetFov = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(HalfFov) / GetMagnification()));
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFov, DeltaSeconds, 15.f));
}

void ASniperCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Mapping = NewObject<UInputMappingContext>(this);

	// The mapping context and the bindings keep these actions alive.
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, MakeUniqueObjectName(this, UInputAction::StaticClass(), Name));
		Action->ValueType = Type;
		return Action;
	};
	auto MapKey = [this](UInputAction* Action, FKey Key, bool bNegate = false, bool bSwizzle = false)
	{
		FEnhancedActionKeyMapping& KeyMapping = Mapping->MapKey(Action, Key);
		if (bNegate)
		{
			KeyMapping.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
		}
		if (bSwizzle) // X -> Y
		{
			KeyMapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Mapping));
		}
	};
	auto MapPair = [&MakeAction, &MapKey](const TCHAR* Name, FKey Positive, FKey Negative)
	{
		UInputAction* Action = MakeAction(Name, EInputActionValueType::Axis1D);
		MapKey(Action, Positive);
		MapKey(Action, Negative, true);
		return Action;
	};
	auto MapButton = [&MakeAction, &MapKey](const TCHAR* Name, FKey Key)
	{
		UInputAction* Action = MakeAction(Name, EInputActionValueType::Boolean);
		MapKey(Action, Key);
		return Action;
	};

	UInputAction* MoveAction = MakeAction(TEXT("Move"), EInputActionValueType::Axis2D);
	MapKey(MoveAction, EKeys::D);
	MapKey(MoveAction, EKeys::A, true);
	MapKey(MoveAction, EKeys::W, false, true);
	MapKey(MoveAction, EKeys::S, true, true);
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASniperCharacter::Move);

	UInputAction* LookAction = MakeAction(TEXT("Look"), EInputActionValueType::Axis2D);
	MapKey(LookAction, EKeys::Mouse2D);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASniperCharacter::Look);

	UInputAction* ZoomAction = MakeAction(TEXT("Zoom"), EInputActionValueType::Axis1D);
	MapKey(ZoomAction, EKeys::MouseWheelAxis);
	Input->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &ASniperCharacter::Zoom);

	Input->BindAction(MapPair(TEXT("Elevation"), EKeys::Up, EKeys::Down),
		ETriggerEvent::Started, this, &ASniperCharacter::Elevation);
	Input->BindAction(MapPair(TEXT("Windage"), EKeys::Right, EKeys::Left),
		ETriggerEvent::Started, this, &ASniperCharacter::Windage);
	Input->BindAction(MapPair(TEXT("Zero"), EKeys::PageUp, EKeys::PageDown),
		ETriggerEvent::Started, this, &ASniperCharacter::ChangeZero);

	Input->BindAction(MapButton(TEXT("Fire"), EKeys::LeftMouseButton),
		ETriggerEvent::Started, this, &ASniperCharacter::Fire);
	Input->BindAction(MapButton(TEXT("Reload"), EKeys::R),
		ETriggerEvent::Started, this, &ASniperCharacter::Reload);
	Input->BindAction(MapButton(TEXT("Crouch"), EKeys::C),
		ETriggerEvent::Started, this, &ASniperCharacter::ToggleCrouch);

	UInputAction* ScopeAction = MapButton(TEXT("Scope"), EKeys::RightMouseButton);
	Input->BindAction(ScopeAction, ETriggerEvent::Started, this, &ASniperCharacter::StartScope);
	Input->BindAction(ScopeAction, ETriggerEvent::Completed, this, &ASniperCharacter::StopScope);

	UInputAction* BreathAction = MapButton(TEXT("HoldBreath"), EKeys::LeftShift);
	Input->BindAction(BreathAction, ETriggerEvent::Started, this, &ASniperCharacter::StartHoldBreath);
	Input->BindAction(BreathAction, ETriggerEvent::Completed, this, &ASniperCharacter::StopHoldBreath);

	if (const APlayerController* Player = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
				ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(Mapping, 0);
		}
	}
}

void ASniperCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddMovementInput(GetActorForwardVector(), Axis.Y);
	AddMovementInput(GetActorRightVector(), Axis.X);
}

void ASniperCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>() * LookSensitivity / GetMagnification();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y); // see bEnableLegacyInputScales in DefaultInput.ini
}

void ASniperCharacter::Zoom(const FInputActionValue& Value)
{
	if (bScoped)
	{
		Magnification = FMath::Clamp(
			Magnification * FMath::Pow(1.15f, Value.Get<float>()), MinMagnification, MaxMagnification);
	}
}

void ASniperCharacter::Elevation(const FInputActionValue& Value)
{
	Rifle->AdjustTurrets(Value.Get<float>() > 0.f ? 1 : -1, 0);
}

void ASniperCharacter::Windage(const FInputActionValue& Value)
{
	Rifle->AdjustTurrets(0, Value.Get<float>() > 0.f ? 1 : -1);
}

void ASniperCharacter::ChangeZero(const FInputActionValue& Value)
{
	Rifle->SetZeroRange(Rifle->GetZeroRange() + (Value.Get<float>() > 0.f ? 100.0 : -100.0));
}

void ASniperCharacter::Fire()
{
	// The camera, not the control rotation, is what the player sees through the scope.
	if (Rifle->Fire(Camera->GetComponentLocation(), Camera->GetComponentRotation()))
	{
		Recoil += RecoilDegrees;
	}
}

void ASniperCharacter::StartScope()
{
	bScoped = true;
}

void ASniperCharacter::StopScope()
{
	bScoped = false;
}

void ASniperCharacter::StartHoldBreath()
{
	bHoldingBreath = true;
}

void ASniperCharacter::StopHoldBreath()
{
	bHoldingBreath = false;
}

void ASniperCharacter::Reload()
{
	Rifle->Reload();
}

void ASniperCharacter::ToggleCrouch()
{
	if (GetCharacterMovement()->IsCrouching())
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}
