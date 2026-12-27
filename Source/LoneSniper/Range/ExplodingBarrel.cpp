#include "Range/ExplodingBarrel.h"

#include "Audio/SoundSubsystem.h"
#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AExplodingBarrel::AExplodingBarrel()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basic(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Drum = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Drum"));
	Drum->SetMobility(EComponentMobility::Movable);
	Drum->SetStaticMesh(Cylinder.Object);
	Drum->SetMaterial(0, Basic.Object);
	Drum->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Drum->SetRelativeScale3D(FVector(0.58, 0.58, 0.88)); // a 200-litre drum
	RootComponent = Drum;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Drum);
	Light->SetUsingAbsoluteLocation(true);
	Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	Light->SetAttenuationRadius(4000.f);
	Light->SetVisibility(false);

	auto AddPuff = [&](const FString& Name)
	{
		UStaticMeshComponent* Puff = CreateDefaultSubobject<UStaticMeshComponent>(*Name);
		Puff->SetupAttachment(Drum);
		Puff->SetAbsolute(true, true, true); // stays put when the drum flies off
		Puff->SetStaticMesh(Sphere.Object);
		Puff->SetMaterial(0, Basic.Object);
		Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Puff->SetCastShadow(false);
		Puff->SetVisibility(false);
		return Puff;
	};
	for (int32 Index = 0; Index < 14; ++Index)
	{
		Fire.Add(AddPuff(FString::Printf(TEXT("Fire%d"), Index)));
		Smoke.Add(AddPuff(FString::Printf(TEXT("Smoke%d"), Index)));
	}
}

void AExplodingBarrel::Setup(UBallisticPhysicalMaterial* Material)
{
	Drum->SetPhysMaterialOverride(Material);
	if (UMaterialInstanceDynamic* Paint = Drum->CreateAndSetMaterialInstanceDynamic(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.6f, 0.02f, 0.01f));
	}
}

float AExplodingBarrel::TakeDamage(float Amount, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	const float Applied = Super::TakeDamage(Amount, Event, EventInstigator, Causer);
	if (!bLit && Applied > 0.f)
	{
		bLit = true;
		Shooter = EventInstigator;
		// Barrels set off by a barrel go one after the other.
		const float Fuse = Event.IsOfType(FRadialDamageEvent::ClassID) ? FMath::FRandRange(0.15f, 0.35f) : 0.02f;
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer, this, &AExplodingBarrel::Explode, Fuse, false);
	}
	return Applied;
}

void AExplodingBarrel::Explode()
{
	const FVector Centre = GetActorLocation();
	UGameplayStatics::ApplyRadialDamageWithFalloff(this, Damage, 0.f, Centre, InnerRadius * 100.f, OuterRadius * 100.f,
		1.f, nullptr, {this}, this, Shooter.Get(), ECC_Visibility);

	if (USoundSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSubsystem>())
	{
		// Stand-ins until there is a recording of an explosion.
		Sounds->PlayAt(TEXT("enemy_fire_150m"), Centre, false);
		Sounds->PlayAt(TEXT("impact_steel"), Centre);
	}

	auto AddPuffs = [&](const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes, bool bFire)
	{
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			FVector Out = FMath::VRand();
			Out.Z = FMath::Abs(Out.Z);
			FPuff& Puff = Puffs.AddDefaulted_GetRef();
			Puff.Mesh = Mesh;
			Puff.Velocity = Out * FMath::FRandRange(200.f, bFire ? 900.f : 400.f) + FVector(0.0, 0.0, bFire ? 200.0 : FMath::FRandRange(150.f, 700.f));
			Puff.Size = bFire ? FMath::FRandRange(1.4f, 2.8f) : FMath::FRandRange(0.8f, 2.f);
			Puff.Start = bFire ? 0.f : FMath::FRandRange(0.25f, 0.6f); // the fire is seen first
			Puff.Life = bFire ? FMath::FRandRange(0.4f, 0.8f) : FMath::FRandRange(1.5f, 3.f);
			Mesh->SetWorldLocation(Centre + Out * 30.0);
			Mesh->SetWorldScale3D(FVector(0.01));
			if (UMaterialInstanceDynamic* Paint = Mesh->CreateAndSetMaterialInstanceDynamic(0))
			{
				const float Grey = FMath::FRandRange(0.02f, 0.07f);
				Paint->SetVectorParameterValue(TEXT("Color"), bFire
					? FLinearColor(1.f, FMath::FRandRange(0.2f, 0.55f), 0.02f) : FLinearColor(Grey, Grey, Grey));
			}
		}
	};
	AddPuffs(Fire, true);
	AddPuffs(Smoke, false);
	Light->SetWorldLocation(Centre + FVector(0.0, 0.0, 150.0));
	Light->SetVisibility(true);

	// The burnt drum is thrown up. It must not push the bodies it lands on.
	if (UMaterialInstanceDynamic* Paint = Drum->CreateAndSetMaterialInstanceDynamic(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.02f));
	}
	Drum->SetCollisionProfileName(TEXT("PhysicsActor"));
	Drum->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	Drum->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Drum->SetSimulatePhysics(true);
	Drum->SetPhysicsLinearVelocity(FVector(FMath::FRandRange(-250.f, 250.f), FMath::FRandRange(-250.f, 250.f), 900.f));
	Drum->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 400.0);
	SetActorTickEnabled(true);
}

void AExplodingBarrel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	bool bBurning = false;
	for (FPuff& Puff : Puffs)
	{
		const float Part = (Age - Puff.Start) / Puff.Life;
		if (Part < 0.f)
		{
			bBurning = true;
			continue;
		}
		if (Part >= 1.f)
		{
			Puff.Mesh->SetVisibility(false);
			continue;
		}
		bBurning = true;
		Puff.Mesh->SetVisibility(true);
		Puff.Velocity *= FMath::Exp(-1.5f * DeltaSeconds);
		Puff.Mesh->AddWorldOffset(Puff.Velocity * DeltaSeconds);
		// Swells quickly, then shrinks away: the material cannot fade.
		const float Swell = FMath::Min(1.f, Part * 5.f) * FMath::Sqrt(1.f - Part);
		Puff.Mesh->SetWorldScale3D(FVector(FMath::Max(0.01f, Puff.Size * Swell)));
	}
	const float Glow = FMath::Max(0.f, 1.f - Age / 0.5f);
	Light->SetIntensity(3000000.f * Glow);
	Light->SetVisibility(Glow > 0.f);
	SetActorTickEnabled(bBurning);
}
