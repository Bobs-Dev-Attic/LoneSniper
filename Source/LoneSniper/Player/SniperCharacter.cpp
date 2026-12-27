#include "Player/SniperCharacter.h"

#include "Animation/AnimSequence.h"
#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/EnemyAnimInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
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
#include "LoneSniper.h"
#include "Player/PlayerCharacterData.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/SniperRifleComponent.h"

namespace
{
constexpr double EyeBelowTop = 14.0; // cm from the top of the capsule
constexpr double MaxAimDistance = 200000.0; // cm
constexpr double CrouchedHalfHeight = 60.0;

/** First bone whose name ends with either text: Mixamo (mixamorig:Head) or Unreal (head). */
FName FindBone(const USkeletalMesh& Mesh, const TCHAR* Mixamo, const TCHAR* Unreal)
{
	const FReferenceSkeleton& Skeleton = Mesh.GetRefSkeleton();
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		const FString Name = Skeleton.GetBoneName(Index).ToString();
		if (Name.EndsWith(Mixamo) || Name.EndsWith(Unreal))
		{
			return Skeleton.GetBoneName(Index);
		}
	}
	return NAME_None;
}
}

ASniperCharacter::ASniperCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// UpdateCamera() places the camera.
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(HipFieldOfView);

	Rifle = CreateDefaultSubobject<USniperRifleComponent>(TEXT("Rifle"));

	Appearance = TSoftObjectPtr<UPlayerCharacterData>(FSoftObjectPath(TEXT("/Game/Player/DA_Player.DA_Player")));
	// Set here and not in ApplyAppearance(): crouching restores the height from the class defaults.
	GetMesh()->SetRelativeLocation(FVector(-12.0, 0.0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCastHiddenShadow(true);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// Placeholder body. Bullets hit the capsule, so none of this collides.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	BodyPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyPivot"));
	BodyPivot->SetupAttachment(GetCapsuleComponent());
	AddPart(TEXT("Torso"), BodyPivot, Cylinder.Object, FVector(-14.0, 0.0, 25.0), FVector(0.26, 0.42, 0.62));
	AddPart(TEXT("LeftLeg"), BodyPivot, Cylinder.Object, FVector(-14.0, -11.0, -46.0), FVector(0.17, 0.17, 0.84));
	AddPart(TEXT("RightLeg"), BodyPivot, Cylinder.Object, FVector(-14.0, 11.0, -46.0), FVector(0.17, 0.17, 0.84));

	RiflePivot = CreateDefaultSubobject<USceneComponent>(TEXT("RiflePivot"));
	RiflePivot->SetupAttachment(GetCapsuleComponent());
	AddPart(TEXT("Head"), RiflePivot, Sphere.Object, FVector(-13.0, 0.0, 2.0), FVector(0.23));
	AddPart(TEXT("Scope"), RiflePivot, Cylinder.Object, FVector(24.0, 0.0, 0.0), FVector(0.045, 0.045, 0.32), FRotator(90.0, 0.0, 0.0));
	AddPart(TEXT("RifleBody"), RiflePivot, Cube.Object, FVector(22.0, 0.0, -7.0), FVector(0.5, 0.05, 0.07));
	AddPart(TEXT("RifleBarrel"), RiflePivot, Cylinder.Object, FVector(77.0, 0.0, -5.0), FVector(0.025, 0.025, 0.65), FRotator(90.0, 0.0, 0.0));
	AddPart(TEXT("RifleStock"), RiflePivot, Cube.Object, FVector(-8.0, 4.0, -12.0), FVector(0.3, 0.04, 0.1));
	AddPart(TEXT("RightArm"), RiflePivot, Cylinder.Object, FVector(1.0, 13.0, -22.0), FVector(0.09, 0.09, 0.4), FRotator(-60.0, -35.0, 0.0));
	AddPart(TEXT("LeftArm"), RiflePivot, Cylinder.Object, FVector(13.0, -11.0, -20.0), FVector(0.09, 0.09, 0.6), FRotator(-65.0, 25.0, 0.0));

	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(CrouchedHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = 350.f;
	GetCharacterMovement()->MaxWalkSpeedCrouched = 150.f;
}

void ASniperCharacter::AddPart(const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Shape,
	const FVector& Centre, const FVector& SizeMetres, const FRotator& Rotation)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Shape);
	Part->SetRelativeLocationAndRotation(Centre, Rotation);
	Part->SetRelativeScale3D(SizeMetres);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastHiddenShadow(true); // keep the shadow while looking through the scope
	BodyParts.Add(Part);
}

void ASniperCharacter::BeginPlay()
{
	Super::BeginPlay();
	AddTickPrerequisiteComponent(GetCharacterMovement()); // the camera follows this frame's position
	GetCapsuleComponent()->SetPhysMaterialOverride(UBallisticPhysicalMaterial::MakeFlesh(this));
	ApplyAppearance();
}

void ASniperCharacter::ApplyAppearance()
{
	Data = Appearance.LoadSynchronous();
	if (!Data || !Data->Mesh)
	{
		Data = nullptr;
		return;
	}
	for (UStaticMeshComponent* Part : BodyParts)
	{
		const FString Name = Part->GetName();
		if (!Name.StartsWith(TEXT("Rifle")) && Name != TEXT("Scope"))
		{
			Part->SetHiddenInGame(true);
			Part->SetCastHiddenShadow(false);
		}
	}
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetSkeletalMesh(Data->Mesh);
	Body->SetRelativeRotation(FRotator(0.0, Data->MeshYaw, 0.0));
	Body->SetAnimInstanceClass(UEnemyAnimInstance::StaticClass());
	Animation = Cast<UEnemyAnimInstance>(Body->GetAnimInstance());

	HeadBone = FindBone(*Data->Mesh, TEXT("Head"), TEXT("head"));
	HipsBone = FindBone(*Data->Mesh, TEXT("Hips"), TEXT("pelvis"));
	SpineBone = FindBone(*Data->Mesh, TEXT("Spine1"), TEXT("spine_03"));
	HandBones[0] = FindBone(*Data->Mesh, TEXT("LeftHand"), TEXT("hand_l"));
	HandBones[1] = FindBone(*Data->Mesh, TEXT("RightHand"), TEXT("hand_r"));
	FootBones[0] = FindBone(*Data->Mesh, TEXT("LeftFoot"), TEXT("foot_l"));
	FootBones[1] = FindBone(*Data->Mesh, TEXT("RightFoot"), TEXT("foot_r"));
}

void ASniperCharacter::UpdateBody(float DeltaSeconds)
{
	if (!Data || !Animation || IsDead())
	{
		return;
	}
	const bool bCrouching = GetCharacterMovement()->IsCrouching();
	const FVector Velocity = GetActorRotation().UnrotateVector(GetVelocity());
	const bool bMoving = Velocity.SizeSquared2D() > 400.0;

	UAnimSequence* Clip = Data->Idle;
	if (bMoving)
	{
		UAnimSequence* Direction = FMath::Abs(Velocity.X) >= FMath::Abs(Velocity.Y)
			? (Velocity.X >= 0.0 ? Data->Forward : Data->Backward)
			: (Velocity.Y >= 0.0 ? Data->Right : Data->Left);
		Clip = Direction ? Direction : Data->Forward ? Data->Forward.Get() : Clip;
	}
	const double Lowered = GetDefault<ACharacter>(GetClass())->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - CrouchedHalfHeight;
	double TargetDrop = 0.0;
	if (bCrouching)
	{
		UAnimSequence* Crouched = bMoving && Data->CrouchMove ? Data->CrouchMove : Data->CrouchIdle;
		TargetDrop = !Crouched ? 2.0 * Lowered : Crouched == Data->CrouchMove ? Data->CrouchMoveDrop : 0.0;
		Clip = Crouched ? Crouched : Clip;
	}
	Animation->PlayLoop(Clip);

	// The rifle sits at the drawn head's right eye, wherever the clip puts the head. Shots
	// still leave from GetPawnViewLocation().
	const USkeletalMeshComponent* Body = GetMesh();
	if (!HeadBone.IsNone())
	{
		RiflePivot->SetWorldLocation(
			Body->GetSocketLocation(HeadBone) + SightRotation.RotateVector(FVector(14.0, 3.0, 7.0)));
	}

	const FTransform& Space = Body->GetComponentTransform();
	auto Direction = [&Space, this](const FVector& Local)
	{
		return Space.InverseTransformVectorNoScale(GetActorRotation().RotateVector(Local)).GetSafeNormal();
	};
	FPoseAdjustment Pose;
	Pose.Hips = HipsBone;
	HipDrop = FMath::FInterpTo(HipDrop, static_cast<float>(TargetDrop), DeltaSeconds, 12.f);
	Pose.HipDrop = HipDrop;
	Pose.Spine = SpineBone;
	Pose.SpineRotation = FQuat(Direction(FVector::RightVector),
		FMath::DegreesToRadians(-0.6 * FRotator::NormalizeAxis(SightRotation.Pitch)));

	const FTransform& Gun = RiflePivot->GetComponentTransform();
	const FVector Grips[] = {FVector(27.0, -2.0, -13.0), FVector(8.0, 1.0, -16.0)};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Out = Side == 0 ? -1.0 : 1.0;
		Pose.Limbs.Add({HandBones[Side], Space.InverseTransformPosition(Gun.TransformPosition(Grips[Side])),
			Direction(FVector(0.0, 0.7 * Out, -1.0))});
		if (HipDrop > 0.1f)
		{
			Pose.Limbs.Add({FootBones[Side], FVector::ZeroVector, Direction(FVector(1.0, 0.3 * Out, 0.0)), true});
		}
	}
	Animation->SetAdjustment(Pose);
}

FVector ASniperCharacter::GetPawnViewLocation() const
{
	return GetActorLocation() + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - EyeBelowTop);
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
		if (Data && Data->Mesh->GetPhysicsAsset())
		{
			RiflePivot->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepWorldTransform, HandBones[1]);
			GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
			GetMesh()->SetSimulatePhysics(true);
		}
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

	const bool bSteady = bHoldingBreath && IsScoped() && Breath > 0.f;
	Breath = FMath::Clamp(Breath + (bSteady ? -DeltaSeconds : DeltaSeconds * 0.5f) / BreathHoldSeconds, 0.f, 1.f);
	if (Breath <= 0.f)
	{
		bHoldingBreath = false; // out of air: the key must be pressed again
	}

	if (!IsDead() && GetSecondsSinceHit() > RecoveryDelay)
	{
		Health = FMath::Min(100.f, Health + RecoveryPerSecond * DeltaSeconds);
	}

	const float Stance = GetCharacterMovement()->IsCrouching() ? CrouchedSwayMils : StandingSwayMils;
	const float Moving = GetVelocity().SizeSquared2D() > 100.f ? 3.f : 1.f;
	SwayScale = FMath::FInterpTo(SwayScale, Stance * Moving * (bSteady ? 0.1f : 1.f), DeltaSeconds, 5.f);
	SwayTime += DeltaSeconds;
	Recoil = FMath::FInterpTo(Recoil, 0.f, DeltaSeconds, 6.f);

	// Slow breathing plus a faster tremor; the frequencies never line up into a visible loop.
	const float MilsToDegrees = 0.0572958f;
	const float SwayPitch = FMath::Sin(SwayTime * 1.7f) * 0.8f + FMath::Sin(SwayTime * 5.3f) * 0.15f;
	const float SwayYaw = FMath::Sin(SwayTime * 1.1f) * 0.6f + FMath::Sin(SwayTime * 4.1f) * 0.15f;

	SightRotation = GetControlRotation();
	SightRotation.Pitch += SwayPitch * SwayScale * MilsToDegrees + Recoil;
	SightRotation.Yaw += SwayYaw * SwayScale * MilsToDegrees;
	UpdateCamera(DeltaSeconds);
}

void ASniperCharacter::UpdateCamera(float DeltaSeconds)
{
	const FVector Eye = GetPawnViewLocation();
	const FVector Forward = SightRotation.Vector();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SniperCamera), false, this);

	if (!IsDead())
	{
		RiflePivot->SetWorldLocationAndRotation(Eye, SightRotation);
		UpdateBody(DeltaSeconds);
	}
	const double Standing = GetDefault<ACharacter>(GetClass())->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	BodyPivot->SetRelativeScale3D(
		FVector(1.0, 1.0, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() / Standing));

	ScopeBlend = FMath::FInterpConstantTo(ScopeBlend, bScoped ? 1.f : 0.f, DeltaSeconds, 1.f / ScopeInSeconds);

	// Smoothed as 1/distance, which is what the camera angle depends on, so that sweeping
	// the crosshair past a near edge does not jerk the view.
	FHitResult Aim;
	const bool bAimHit = GetWorld()->LineTraceSingleByChannel(Aim, Eye, Eye + Forward * MaxAimDistance, ECC_Bullet, Params);
	const double AimDistance = bAimHit ? FMath::Max(Aim.Distance, 300.0) : MaxAimDistance;
	InverseAimDistance = FMath::FInterpTo(InverseAimDistance, static_cast<float>(1.0 / AimDistance), DeltaSeconds, 15.f);

	// Pull the camera in when a wall is behind the player.
	FVector Shoulder = Eye + SightRotation.RotateVector(ShoulderOffset);
	FHitResult Wall;
	if (GetWorld()->SweepSingleByChannel(
			Wall, Eye, Shoulder, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.f), Params))
	{
		Shoulder = Wall.Location;
	}

	if (IsScoped())
	{
		Camera->SetWorldLocationAndRotation(Eye, SightRotation);
	}
	else
	{
		const FVector Location = FMath::Lerp(Shoulder, Eye, static_cast<double>(FMath::SmoothStep(0.f, 1.f, ScopeBlend)));
		const FVector AimPoint = Eye + Forward / FMath::Max(InverseAimDistance, 1.f / static_cast<float>(MaxAimDistance));
		Camera->SetWorldLocationAndRotation(Location, (AimPoint - Location).Rotation());
	}

	// Too close to draw the body: scoped, or backed against a wall.
	const bool bHideBody = FVector::DistSquared(Camera->GetComponentLocation(), Eye) < FMath::Square(70.0);
	for (UStaticMeshComponent* Part : BodyParts)
	{
		Part->SetOwnerNoSee(bHideBody);
	}
	GetMesh()->SetOwnerNoSee(bHideBody);

	// Scope zoom narrows the main camera, which avoids rendering the scene twice.
	const float HalfFov = FMath::DegreesToRadians(HipFieldOfView * 0.5f);
	const float TargetFov = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(HalfFov) / GetMagnification()));
	Camera->SetFieldOfView(IsScoped() ? FMath::FInterpTo(Camera->FieldOfView, TargetFov, DeltaSeconds, 15.f) : TargetFov);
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
	const float ForwardSpeed = GetDefault<ACharacter>(GetClass())->GetCharacterMovement()->MaxWalkSpeed;
	GetCharacterMovement()->MaxWalkSpeed = Axis.Y < 0.0 ? BackwardSpeed : ForwardSpeed;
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
	if (Rifle->Fire(GetPawnViewLocation(), SightRotation))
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
