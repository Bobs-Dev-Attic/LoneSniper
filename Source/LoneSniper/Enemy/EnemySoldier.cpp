#include "Enemy/EnemySoldier.h"

#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Audio/SoundSubsystem.h"
#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Ballistics/BallisticsRandom.h"
#include "Ballistics/SniperAmmoData.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/EnemyAnimInstance.h"
#include "Enemy/EnemyCharacterData.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "LoneSniper.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float DefaultWalkSpeed = 150.f;
constexpr float DefaultRunSpeed = 400.f;

bool IsUsable(const UEnemyCharacterData* Look)
{
	if (Look && Look->Mesh && Look->Mesh->GetPhysicsAsset())
	{
		return true;
	}
	UE_LOG(LogTemp, Warning, TEXT("%s needs a mesh with a physics asset."), *GetNameSafe(Look));
	return false;
}

/** The next look in /Game/Enemies, starting with a random one, so that enemies near each other differ. */
UEnemyCharacterData* NextLook()
{
	IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
	Registry.ScanPathsSynchronous({TEXT("/Game/Enemies")});
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(TEXT("/Game/Enemies"), Assets);
	Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });

	TArray<UEnemyCharacterData*> Looks;
	for (const FAssetData& Asset : Assets)
	{
		UEnemyCharacterData* Look = Cast<UEnemyCharacterData>(Asset.GetAsset());
		if (Look && IsUsable(Look))
		{
			Looks.Add(Look);
		}
	}
	static uint32 Turn = FMath::Rand();
	return Looks.IsEmpty() ? nullptr : Looks[Turn++ % Looks.Num()];
}

/** Understands both Unreal (spine_03) and Mixamo (mixamorig:Spine2) bone names. */
EHitZone ZoneOfBone(FName Bone)
{
	const FString Name = Bone.ToString();
	for (const TCHAR* Part : {TEXT("head"), TEXT("neck")})
	{
		if (Name.Contains(Part))
		{
			return EHitZone::Head;
		}
	}
	for (const TCHAR* Part : {TEXT("spine"), TEXT("pelvis"), TEXT("hips"), TEXT("clavicle"), TEXT("shoulder")})
	{
		if (Name.Contains(Part))
		{
			return EHitZone::Torso;
		}
	}
	return EHitZone::Limb;
}

/** Tuned so a .308 kills with one head or torso hit out to 1000 m, but not a limb hit. */
float DamageScale(EHitZone Zone)
{
	switch (Zone)
	{
	case EHitZone::Head: return 100.f;
	case EHitZone::Torso: return 15.f;
	default: return 1.5f;
	}
}

void OnlyBlockBullets(UPrimitiveComponent& Component)
{
	Component.SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Component.SetCollisionResponseToAllChannels(ECR_Ignore);
	Component.SetCollisionResponseToChannel(ECC_Bullet, ECR_Block);
}
}

AEnemySoldier::AEnemySoldier()
{
	PrimaryActorTick.bCanEverTick = true;

	// Bullets hit the body, not the movement capsule around it.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Bullet, ECR_Ignore);

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0, 360.0, 0.0);

	// Always animate: the player can be zoomed in on a very distant enemy.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	OnlyBlockBullets(*GetMesh());

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	DummyBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DummyBody"));
	DummyBody->SetupAttachment(GetCapsuleComponent());
	DummyBody->SetStaticMesh(Cylinder.Object);
	DummyBody->SetRelativeLocation(FVector(0.0, 0.0, -14.0));
	DummyBody->SetRelativeScale3D(FVector(0.3, 0.45, 1.48));
	OnlyBlockBullets(*DummyBody);

	DummyHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DummyHead"));
	DummyHead->SetupAttachment(GetCapsuleComponent());
	DummyHead->SetStaticMesh(Sphere.Object);
	DummyHead->SetRelativeLocation(FVector(0.0, 0.0, 74.0));
	DummyHead->SetRelativeScale3D(FVector(0.24));
	OnlyBlockBullets(*DummyHead);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> M16(TEXT("/Game/Weapons/M16/SM_M16.SM_M16"));
	Rifle = CreateDefaultSubobject<USceneComponent>(TEXT("Rifle"));
	Rifle->SetupAttachment(GetCapsuleComponent());
	auto AddPart = [this](const TCHAR* Name, UStaticMesh* Shape, const FVector& Location, const FVector& Scale)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Rifle);
		Part->SetStaticMesh(Shape);
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Part;
	};
	AddPart(TEXT("RifleModel"), M16.Object, FVector::ZeroVector, FVector::OneVector);

	// Large enough to spot from a few hundred metres through the scope.
	FlashMesh = AddPart(TEXT("FlashMesh"), Sphere.Object, FVector(75.0, 0.0, 6.0), FVector(0.25, 0.15, 0.15));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basic(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	FlashMesh->SetMaterial(0, Basic.Object);
	FlashMesh->SetCastShadow(false);
	FlashMesh->SetVisibility(false);
	FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
	FlashLight->SetupAttachment(Rifle);
	FlashLight->SetRelativeLocation(FVector(84.0, 0.0, 6.0));
	FlashLight->SetIntensity(50000.f);
	FlashLight->SetLightColor(FLinearColor(1.f, 0.7f, 0.35f));
	FlashLight->SetVisibility(false);
}

void AEnemySoldier::SetRoute(const TArray<FVector>& PatrolPoints, const FVector& CoverPoint)
{
	Patrol = PatrolPoints;
	Cover = CoverPoint;
	PatrolIndex = 0;
}

void AEnemySoldier::BeginPlay()
{
	Super::BeginPlay();
	Spread = FirstShotSpreadMils;
	Rounds = MagazineSize;
	if (!Ammo)
	{
		Ammo = NewObject<USniperAmmoData>(this);
		Ammo->DisplayName = INVTEXT("5.56 62gr");
		Ammo->MassGrams = 4.0;
		Ammo->DiameterMm = 5.7;
		Ammo->MuzzleSpeed = 930.0;
		Ammo->MuzzleSpeedDeviation = 5.0;
		Ammo->G7BallisticCoefficient = 0.151;
	}
	if (UMaterialInstanceDynamic* Fire = FlashMesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Fire->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.55f, 0.05f));
	}
	ApplyAppearance();
	if (UBallisticsSubsystem* Subsystem = GetWorld()->GetSubsystem<UBallisticsSubsystem>())
	{
		Subsystem->OnBulletImpact.AddDynamic(this, &AEnemySoldier::HandleImpact);
	}
}

void AEnemySoldier::ApplyAppearance()
{
	UBallisticPhysicalMaterial* Flesh = UBallisticPhysicalMaterial::MakeFlesh(this);
	DummyBody->SetPhysMaterialOverride(Flesh);
	DummyHead->SetPhysMaterialOverride(Flesh);

	Data = Appearance.IsNull() ? NextLook() : Appearance.LoadSynchronous();
	if (!Data || !IsUsable(Data))
	{
		Data = nullptr;
		return;
	}

	for (UStaticMeshComponent* Dummy : {DummyBody.Get(), DummyHead.Get()})
	{
		Dummy->SetVisibility(false);
		Dummy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetSkeletalMesh(Data->Mesh);
	Body->SetPhysMaterialOverride(Flesh);
	Body->SetRelativeLocationAndRotation(
		FVector(0.0, 0.0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.0, Data->MeshYaw, 0.0));
	Body->SetAnimInstanceClass(UEnemyAnimInstance::StaticClass());
	Animation = Cast<UEnemyAnimInstance>(Body->GetAnimInstance());
	if (Animation)
	{
		Animation->SetStartFraction(FMath::FRand());
	}

	RightHandBone = !Data->HandBone.IsNone() ? Data->HandBone
		: UEnemyAnimInstance::FindBone(*Data->Mesh, TEXT("RightHand"), TEXT("hand_r"));
	LeftHandBone = UEnemyAnimInstance::FindBone(*Data->Mesh, TEXT("LeftHand"), TEXT("hand_l"));
	HeadBone = UEnemyAnimInstance::FindBone(*Data->Mesh, TEXT("Head"), TEXT("head"));
	if (Data->Reload && !RightHandBone.IsNone() && !LeftHandBone.IsNone())
	{
		RifleInHand = UEnemyAnimInstance::RifleInHand(*Data->Reload, RightHandBone, LeftHandBone);
	}
	if (!RightHandBone.IsNone())
	{
		Rifle->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, RightHandBone);
	}
}

void AEnemySoldier::SetState(EEnemyState NewState, float Seconds)
{
	State = NewState;
	StateTimer = Seconds;
}

void AEnemySoldier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTimer -= DeltaSeconds;
	if (State == EEnemyState::Dead)
	{
		UpdateDeath();
		return;
	}
	CombatTimer -= DeltaSeconds;

	switch (State)
	{
	case EEnemyState::Patrol:
		PauseTimer -= DeltaSeconds;
		if (PauseTimer <= 0.f && Patrol.IsValidIndex(PatrolIndex)
			&& WalkTo(Patrol[PatrolIndex], Data ? Data->WalkSpeed : DefaultWalkSpeed))
		{
			PatrolIndex = (PatrolIndex + 1) % Patrol.Num();
			PauseTimer = FMath::FRandRange(2.f, 6.f);
		}
		break;

	case EEnemyState::Startled:
		if (StateTimer <= 0.f)
		{
			SetState(EEnemyState::RunToCover);
		}
		break;

	case EEnemyState::RunToCover:
		if (WalkTo(Cover, Data ? Data->RunSpeed : DefaultRunSpeed))
		{
			Hide();
		}
		break;

	case EEnemyState::InCover:
		FaceThreat(DeltaSeconds);
		if (StateTimer <= 0.f)
		{
			if (bReloading)
			{
				bReloading = false;
				Rounds = MagazineSize;
			}
			if (CombatTimer > 0.f && Threat.IsValid())
			{
				StartShooting();
			}
			else
			{
				Spread = FirstShotSpreadMils;
				SetState(EEnemyState::Patrol);
			}
		}
		break;

	case EEnemyState::Shooting:
		FaceThreat(DeltaSeconds);
		if (StateTimer <= 0.f)
		{
			if (ShotsLeft > 0 && CanSeeThreat())
			{
				Shoot();
				--ShotsLeft;
				--Rounds;
				StateTimer = FMath::FRandRange(0.6f, 1.2f);
			}
			else
			{
				Hide();
			}
		}
		break;

	default:
		break;
	}
	Animate();
	HoldRifle(DeltaSeconds);
}

void AEnemySoldier::FaceThreat(float DeltaSeconds)
{
	if (const APawn* Target = Threat.Get())
	{
		const FRotator Facing(0.0, (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.0);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 6.f));
	}
}

void AEnemySoldier::Hide()
{
	SetState(EEnemyState::InCover, FMath::FRandRange(1.5f, 4.f));
	if (Rounds <= 0 && Animation && Data->Reload)
	{
		bReloading = true;
		Animation->PlayOnce(Data->Reload, 0.3f);
		StateTimer = Data->Reload->GetPlayLength() / FMath::Max(0.1f, Data->Reload->RateScale);
	}
}

void AEnemySoldier::StartShooting()
{
	ShotsLeft = FMath::RandRange(1, 3);
	if (Data && Data->Reload)
	{
		ShotsLeft = FMath::Min(ShotsLeft, Rounds);
	}
	SetState(EEnemyState::Shooting, FMath::FRandRange(1.2f, 2.f)); // time to aim
}

FVector AEnemySoldier::GetFiringPoint() const
{
	return GetActorLocation() + FVector(0.0, 0.0, 62.0); // about eye height
}

bool AEnemySoldier::CanSeeThreat() const
{
	const APawn* Target = Threat.Get();
	if (!Target)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemySight), false, this);
	Params.AddIgnoredActor(Target);
	return !GetWorld()->LineTraceTestByChannel(
		GetFiringPoint(), Target->GetPawnViewLocation(), ECC_Visibility, Params);
}

void AEnemySoldier::Shoot()
{
	UBallisticsSubsystem* Subsystem = GetWorld()->GetSubsystem<UBallisticsSubsystem>();
	const APawn* Target = Threat.Get();
	if (!Subsystem || !Target)
	{
		return;
	}
	// Moving 3 m makes the enemy find the range again.
	const FVector TargetLocation = Target->GetPawnViewLocation() - FVector(0.0, 0.0, 10.0);
	if (FVector::Dist(TargetLocation, LastThreatLocation) > 300.0)
	{
		Spread = FirstShotSpreadMils;
		LastThreatLocation = TargetLocation;
	}

	const FVector Muzzle = GetFiringPoint();
	const FQuat Sight = (TargetLocation - Muzzle).Rotation().Quaternion();
	const FVector Wind = Sight.UnrotateVector(Subsystem->GetWind());
	Ballistics::Environment Weather = Subsystem->GetEnvironment();
	Weather.Wind = {Wind.X, Wind.Y, Wind.Z};

	double Elevation = 0.0;
	double Azimuth = 0.0;
	const double Range = FVector::Dist(TargetLocation, Muzzle) / 100.0;
	if (!Ballistics::SolveAim(Ammo->ToProjectile(), Weather, Range, Elevation, Azimuth))
	{
		return; // out of range
	}
	Elevation += Ballistics::RandomNormal() * Spread / 1000.0;
	Azimuth += Ballistics::RandomNormal() * Spread / 1000.0;
	const FRotator Offset(FMath::RadiansToDegrees(Elevation), FMath::RadiansToDegrees(Azimuth), 0.0);
	const double ShotSpeedScale = 1.0 + Ballistics::RandomNormal() * Ammo->MuzzleSpeedDeviation / Ammo->MuzzleSpeed;
	Subsystem->FireBullet(this, *Ammo, Muzzle, Sight.RotateVector(Offset.Vector()), ShotSpeedScale);

	Spread = FMath::Max(BestSpreadMils, Spread * SpreadPerShot);
	FlashTimer = 0.06f;
	if (USoundSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSubsystem>())
	{
		Sounds->PlayAt(Range < 235.0 ? TEXT("enemy_fire_150m") : Range < 385.0 ? TEXT("enemy_fire_320m") : TEXT("enemy_fire_450m"),
			Muzzle, false);
	}
}

void AEnemySoldier::HoldRifle(float DeltaSeconds)
{
	const APawn* Target = Threat.Get();
	const bool bAiming = State == EEnemyState::Shooting && Target;
	const FRotator Direction = bAiming ? (Target->GetPawnViewLocation() - GetFiringPoint()).Rotation()
									   : FRotator(-35.0, GetActorRotation().Yaw, 0.0);
	if (Animation && !HeadBone.IsNone() && !LeftHandBone.IsNone() && !RightHandBone.IsNone())
	{
		HoldRifleInHands(bAiming, Direction, DeltaSeconds);
	}
	else
	{
		Rifle->SetWorldRotation(Direction);
		// At the shoulder when aiming, at the waist otherwise.
		const FVector Local = bAiming ? FVector(30.0, 12.0, 54.0) : FVector(25.0, 12.0, 15.0);
		Rifle->SetWorldLocation(GetActorTransform().TransformPosition(Local));
	}

	FlashTimer -= DeltaSeconds;
	FlashMesh->SetVisibility(FlashTimer > 0.f);
	FlashLight->SetVisibility(FlashTimer > 0.f);
}

void AEnemySoldier::HoldRifleInHands(bool bAiming, const FRotator& AimDirection, float DeltaSeconds)
{
	if (bAiming)
	{
		LastAim = AimDirection;
	}
	AimBlend = FMath::FInterpConstantTo(AimBlend, bAiming ? 1.f : 0.f, DeltaSeconds, 4.f);

	// Carried: the clip moves the hands and the rifle lies between them. Aiming: the rifle
	// is at the drawn head's eye and the hands follow it.
	const USkeletalMeshComponent* Body = GetMesh();
	const FVector Right = Body->GetSocketLocation(RightHandBone);
	const FVector Left = Body->GetSocketLocation(LeftHandBone);
	// While reloading, the left hand lets go of the rifle.
	const FTransform Carried(bReloading ? Body->GetSocketQuaternion(RightHandBone) * RifleInHand
		: (Left - Right).ToOrientationQuat(), Right);
	const FTransform Aimed(LastAim, Body->GetSocketLocation(HeadBone) + LastAim.RotateVector(FVector(15.0, 4.0, -6.0)));
	FTransform Gun;
	Gun.Blend(Carried, Aimed, FMath::SmoothStep(0.f, 1.f, AimBlend));
	Rifle->SetWorldLocationAndRotation(Gun.GetLocation(), Gun.GetRotation());

	FPoseAdjustment Pose;
	if (AimBlend > 0.f)
	{
		const FTransform& Space = Body->GetComponentTransform();
		auto AddHand = [&](FName Hand, const FVector& Grip, double Out)
		{
			FLimbGoal& Goal = Pose.Limbs.AddDefaulted_GetRef();
			Goal.End = Hand;
			Goal.Target = Space.InverseTransformPosition(Aimed.TransformPosition(Grip));
			Goal.Pole = Space.InverseTransformVectorNoScale(
				GetActorRotation().RotateVector(FVector(0.0, 0.7 * Out, -1.0))).GetSafeNormal();
			Goal.Alpha = FMath::SmoothStep(0.f, 1.f, AimBlend);
		};
		AddHand(LeftHandBone, FVector(27.0, -2.0, -6.0), -1.0);
		AddHand(RightHandBone, FVector(-1.0, 1.0, -7.0), 1.0);
	}
	Animation->SetAdjustment(Pose);
}

bool AEnemySoldier::WalkTo(const FVector& Destination, float Speed)
{
	const FVector Offset = Destination - GetActorLocation();
	if (Offset.SizeSquared2D() < FMath::Square(40.0))
	{
		return true;
	}
	GetCharacterMovement()->MaxWalkSpeed = Speed * SpeedScale;
	AddMovementInput(Offset.GetSafeNormal2D());
	return false;
}

void AEnemySoldier::Animate()
{
	if (!Data)
	{
		// The dummy cannot crouch, so it sinks behind the wall.
		const double Drop = State == EEnemyState::InCover ? 70.0 : 0.0;
		DummyBody->SetRelativeLocation(FVector(0.0, 0.0, -14.0 - Drop));
		DummyHead->SetRelativeLocation(FVector(0.0, 0.0, 74.0 - Drop));
		return;
	}
	if (!Animation)
	{
		return;
	}
	if (bReloading)
	{
		return; // started in Hide()
	}
	UAnimSequence* Clip = Data->Idle;
	if (GetVelocity().SizeSquared2D() > 400.0)
	{
		Clip = State == EEnemyState::RunToCover ? Data->Run : Data->Walk;
	}
	else if (State == EEnemyState::InCover && Data->Cover)
	{
		Clip = Data->Cover;
	}
	else if (State == EEnemyState::Shooting && Data->Aim)
	{
		Clip = Data->Aim;
	}
	Animation->PlayLoop(Clip);
}

void AEnemySoldier::HandleImpact(const FBulletImpact& Impact)
{
	APawn* Shooter = Cast<APawn>(Impact.Shooter.Get());
	const double Distance = FVector::Dist(Impact.Location, GetActorLocation()) / 100.0;
	if (State == EEnemyState::Dead || Distance > AlarmRadius || !Shooter || Shooter->IsA<AEnemySoldier>())
	{
		return;
	}
	Threat = Shooter;
	CombatTimer = CombatSeconds;
	if (State == EEnemyState::Patrol)
	{
		SetState(EEnemyState::Startled, FMath::FRandRange(0.2f, 0.7f));
	}
	else if (State == EEnemyState::Shooting && Distance < 3.0)
	{
		Hide(); // suppressed
	}
}

EHitZone AEnemySoldier::FindHitZone(const FHitResult& Hit, const FVector& Direction) const
{
	if (!Data)
	{
		return Hit.GetComponent() == DummyHead.Get() ? EHitZone::Head : EHitZone::Torso;
	}
	// An arm is often in front of the chest, so use the most serious part along
	// the bullet's path and not just the first one it touches.
	EHitZone Worst = ZoneOfBone(Hit.BoneName);
	const FVector Start = Hit.ImpactPoint - Direction;
	const FVector End = Hit.ImpactPoint + Direction * 60.0;
	for (const FBodyInstance* Body : GetMesh()->Bodies)
	{
		FHitResult Inner;
		if (Body && Body->GetBodySetup() && Body->LineTrace(Inner, Start, End, false))
		{
			Worst = FMath::Max(Worst, ZoneOfBone(Body->GetBodySetup()->BoneName));
		}
	}
	return Worst;
}

float AEnemySoldier::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	if (Cast<AEnemySoldier>(Causer))
	{
		return 0.f; // no friendly fire
	}
	const float Base = Super::TakeDamage(Damage, Event, EventInstigator, Causer);
	if (Event.IsOfType(FRadialDamageEvent::ClassID))
	{
		TakeBlast(Base, Base / Damage, static_cast<const FRadialDamageEvent&>(Event).Origin);
		return Base;
	}
	if (!Event.IsOfType(FPointDamageEvent::ClassID))
	{
		return Base;
	}
	const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(Event);
	const FHitResult& Hit = Point.HitInfo;
	const FVector Direction = Point.ShotDirection;
	USoundSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSubsystem>();

	float Applied = 0.f;
	if (State != EEnemyState::Dead)
	{
		const EHitZone Zone = FindHitZone(Hit, Direction);
		Applied = Damage * DamageScale(Zone);
		Health -= Applied;
		SpeedScale = 0.6f; // wounded
		if (Sounds)
		{
			Sounds->PlayAt(Zone == EHitZone::Head ? TEXT("impact_helmet") : TEXT("impact_flesh"), Hit.ImpactPoint);
			if (Zone != EHitZone::Head)
			{
				Sounds->PlayAt(Health > 0.f ? TEXT("enemy_grunt") : TEXT("enemy_death"), GetActorLocation(), true, 0.12f);
			}
		}
		if (Health <= 0.f)
		{
			Die(Zone, Direction);
		}
	}
	else
	{
		GoLimp(); // hit again while falling
		if (Sounds)
		{
			Sounds->PlayAt(TEXT("impact_flesh"), Hit.ImpactPoint);
		}
	}
	if (bLimp)
	{
		UPrimitiveComponent* Body = Data ? static_cast<UPrimitiveComponent*>(GetMesh()) : DummyBody.Get();
		Body->AddImpulseAtLocation(Direction * HitImpulse, Hit.ImpactPoint, Data ? Hit.BoneName : NAME_None);
	}
	return Applied;
}

void AEnemySoldier::TakeBlast(float Damage, float Strength, const FVector& Origin)
{
	const bool bWasAlive = State != EEnemyState::Dead;
	Health -= Damage;
	if (bWasAlive)
	{
		SpeedScale = 0.6f; // wounded
		if (USoundSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSubsystem>())
		{
			Sounds->PlayAt(Health > 0.f ? TEXT("enemy_grunt") : TEXT("enemy_death"), GetActorLocation(), true, 0.12f);
		}
	}
	if (Health > 0.f)
	{
		return;
	}
	if (bWasAlive)
	{
		StopActing();
	}
	GoLimp(); // no clip: physics carries the body
	if (Data)
	{
		UEnemyAnimInstance::ThrowRagdoll(*GetMesh(), Origin, Strength);
	}
	else
	{
		const FVector Away = (GetActorLocation() - Origin).GetSafeNormal2D();
		DummyBody->SetPhysicsLinearVelocity((Away + FVector(0.0, 0.0, 0.75)) * FMath::Lerp(200.f, 750.f, Strength));
	}
}

UAnimSequence* AEnemySoldier::PickDeath(EHitZone Zone, const FVector& ShotDirection) const
{
	if (!Data || !Animation || GetVelocity().SizeSquared2D() > FMath::Square(200.0))
	{
		return nullptr; // the clips start from standing or crouching still
	}
	const bool bFromBehind = (ShotDirection | GetActorForwardVector()) > 0.0;
	if (Zone == EHitZone::Head)
	{
		if (State == EEnemyState::InCover) // crouching
		{
			return bFromBehind ? nullptr : Data->HeadshotCrouching.Get();
		}
		return bFromBehind ? Data->HeadshotBack.Get() : Data->HeadshotFront.Get();
	}
	const TArray<TObjectPtr<UAnimSequence>>& Clips =
		bFromBehind && !Data->DeathsFromBehind.IsEmpty() ? Data->DeathsFromBehind : Data->Deaths;
	return Clips.IsEmpty() ? nullptr : Clips[FMath::RandHelper(Clips.Num())].Get();
}

void AEnemySoldier::Die(EHitZone Zone, const FVector& ShotDirection)
{
	UAnimSequence* Clip = PickDeath(Zone, ShotDirection); // before the state and speed change
	StopActing();
	if (Clip)
	{
		Animation->SetAdjustment(FPoseAdjustment());
		Animation->PlayOnce(Clip);
		StateTimer = Clip->GetPlayLength() * 0.75f; // the rest is lying still
	}
	else
	{
		GoLimp();
	}
}

void AEnemySoldier::StopActing()
{
	SetState(EEnemyState::Dead);
	bReloading = false;
	FlashMesh->SetVisibility(false);
	FlashLight->SetVisibility(false);
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->StopMovementImmediately();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AEnemySoldier::UpdateDeath()
{
	const FVector Head = Data ? GetMesh()->GetSocketLocation(HeadBone) : DummyHead->GetComponentLocation();
	const double Feet = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (!bOnGround && Head.Z - Feet < 45.0)
	{
		bOnGround = true;
		if (USoundSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSubsystem>())
		{
			Sounds->PlayAt(TEXT("enemy_body_fall"), Head);
		}
	}
	if (bLimp)
	{
		return;
	}
	// The clip knows nothing about walls: let physics take over before the body enters one.
	bool bGoLimp = StateTimer <= 0.f;
	const FVector Centre = GetActorLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyDeath), false, this);
	FCollisionObjectQueryParams World(ECC_WorldStatic);
	World.AddObjectTypesToQuery(ECC_WorldDynamic);
	for (const FName Bone : {HeadBone, LeftHandBone, RightHandBone})
	{
		// Level with the bone, but clear of the ground.
		const FVector Reach = GetMesh()->GetSocketLocation(Bone) - Centre;
		const FVector Start = Centre + FVector(0.0, 0.0, FMath::Max(Reach.Z, -60.0));
		const FVector End = Start + Reach.GetSafeNormal2D() * (Reach.Size2D() + 30.0);
		bGoLimp |= GetWorld()->LineTraceTestByObjectType(Start, End, World, Params);
	}
	if (bGoLimp)
	{
		GoLimp();
	}
}

void AEnemySoldier::GoLimp()
{
	if (bLimp)
	{
		return;
	}
	bLimp = true;
	if (Data)
	{
		UEnemyAnimInstance::StartRagdoll(*GetMesh());
	}
	else
	{
		DummyHead->AttachToComponent(DummyBody, FAttachmentTransformRules::KeepWorldTransform);
		Rifle->AttachToComponent(DummyBody, FAttachmentTransformRules::KeepWorldTransform);
		DummyBody->SetCollisionProfileName(TEXT("Ragdoll"));
		DummyBody->SetSimulatePhysics(true);
		DummyBody->WakeAllRigidBodies();
	}
}
