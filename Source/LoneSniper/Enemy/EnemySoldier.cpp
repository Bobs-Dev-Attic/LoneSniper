#include "Enemy/EnemySoldier.h"

#include "Animation/AnimSequence.h"
#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Components/CapsuleComponent.h"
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
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float DefaultWalkSpeed = 150.f;
constexpr float DefaultRunSpeed = 400.f;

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
	Appearance = TSoftObjectPtr<UEnemyCharacterData>(FSoftObjectPath(TEXT("/Game/Enemies/DA_Enemy.DA_Enemy")));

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
	ApplyAppearance();
	if (UBallisticsSubsystem* Subsystem = GetWorld()->GetSubsystem<UBallisticsSubsystem>())
	{
		Subsystem->OnBulletImpact.AddDynamic(this, &AEnemySoldier::HandleImpact);
	}
}

void AEnemySoldier::ApplyAppearance()
{
	UBallisticPhysicalMaterial* Flesh = NewObject<UBallisticPhysicalMaterial>(this);
	Flesh->BulletStrengthMPa = 1.0;
	Flesh->BulletDensity = 1060.0;
	Flesh->RicochetAngleDegrees = 0.0;
	DummyBody->SetPhysMaterialOverride(Flesh);
	DummyHead->SetPhysMaterialOverride(Flesh);

	Data = Appearance.LoadSynchronous();
	if (Data && (!Data->Mesh || !Data->Mesh->GetPhysicsAsset()))
	{
		UE_LOG(LogTemp, Warning, TEXT("%s needs a mesh with a physics asset; showing the dummy."), *Data->GetName());
		Data = nullptr;
	}
	if (!Data)
	{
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
}

void AEnemySoldier::SetState(EEnemyState NewState, float Seconds)
{
	State = NewState;
	StateTimer = Seconds;
}

void AEnemySoldier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == EEnemyState::Dead)
	{
		return;
	}
	StateTimer -= DeltaSeconds;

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
			SetState(EEnemyState::InCover, CoverSeconds);
		}
		break;

	case EEnemyState::InCover:
	{
		const FRotator Facing(0.0, (Threat - GetActorLocation()).Rotation().Yaw, 0.0);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 6.f));
		if (StateTimer <= 0.f)
		{
			SetState(EEnemyState::Patrol);
		}
		break;
	}

	default:
		break;
	}
	Animate();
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
	if (!Animation || !Data)
	{
		return;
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
	Animation->PlayLoop(Clip);
}

void AEnemySoldier::HandleImpact(const FBulletImpact& Impact)
{
	if (State == EEnemyState::Dead || FVector::Dist(Impact.Location, GetActorLocation()) > AlarmRadius * 100.0)
	{
		return;
	}
	if (const AActor* Shooter = Impact.Shooter.Get())
	{
		Threat = Shooter->GetActorLocation();
	}
	if (State == EEnemyState::Patrol)
	{
		SetState(EEnemyState::Startled, FMath::FRandRange(0.2f, 0.7f));
	}
	else if (State == EEnemyState::InCover)
	{
		StateTimer = CoverSeconds; // still under fire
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
	const float Base = Super::TakeDamage(Damage, Event, EventInstigator, Causer);
	if (!Event.IsOfType(FPointDamageEvent::ClassID))
	{
		return Base;
	}
	const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(Event);
	const FHitResult& Hit = Point.HitInfo;
	const FVector Direction = Point.ShotDirection;

	float Applied = 0.f;
	if (State != EEnemyState::Dead)
	{
		Applied = Damage * DamageScale(FindHitZone(Hit, Direction));
		Health -= Applied;
		SpeedScale = 0.6f; // wounded
		if (Health <= 0.f)
		{
			Die();
		}
	}
	if (State == EEnemyState::Dead)
	{
		UPrimitiveComponent* Body = Data ? static_cast<UPrimitiveComponent*>(GetMesh()) : DummyBody.Get();
		Body->AddImpulseAtLocation(Direction * HitImpulse, Hit.ImpactPoint, Data ? Hit.BoneName : NAME_None);
	}
	return Applied;
}

void AEnemySoldier::Die()
{
	SetState(EEnemyState::Dead);
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->StopMovementImmediately();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (!Data)
	{
		DummyHead->AttachToComponent(DummyBody, FAttachmentTransformRules::KeepWorldTransform);
	}
	UPrimitiveComponent* Body = Data ? static_cast<UPrimitiveComponent*>(GetMesh()) : DummyBody.Get();
	Body->SetCollisionProfileName(TEXT("Ragdoll"));
	Body->SetSimulatePhysics(true);
	Body->WakeAllRigidBodies();
}
