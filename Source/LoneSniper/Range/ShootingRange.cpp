#include "Range/ShootingRange.h"

#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Ballistics/BallisticsSubsystem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/EnemySoldier.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Range/ExplodingBarrel.h"
#include "UObject/ConstructorHelpers.h"

ARangeBlock::ARangeBlock()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basic(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(Cube.Object);
	Mesh->SetMaterial(0, Basic.Object);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	RootComponent = Mesh;
	HoleMesh = Sphere.Object;
	BaseMaterial = Basic.Object;
}

void ARangeBlock::Setup(const FVector& SizeMetres, const FLinearColor& Colour, UBallisticPhysicalMaterial* Material)
{
	SetActorScale3D(SizeMetres); // the engine cube is 1 m wide
	Mesh->SetPhysMaterialOverride(Material);
	if (UMaterialInstanceDynamic* Paint = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), Colour);
	}
}

float ARangeBlock::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	if (Event.IsOfType(FPointDamageEvent::ClassID))
	{
		const FHitResult& Hit = static_cast<const FPointDamageEvent&>(Event).HitInfo;

		UStaticMeshComponent* Hole = nullptr;
		if (Holes.Num() >= 30)
		{
			Hole = Holes[0]; // reuse the oldest
			Holes.RemoveAt(0);
		}
		else
		{
			Hole = NewObject<UStaticMeshComponent>(this);
			Hole->SetMobility(EComponentMobility::Movable);
			Hole->SetStaticMesh(HoleMesh);
			Hole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Hole->RegisterComponent();
			if (UMaterialInstanceDynamic* Paint = Hole->CreateDynamicMaterialInstance(0, BaseMaterial))
			{
				Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.9f, 0.05f, 0.02f));
			}
		}
		// Larger than a real hole so it can be seen through the scope at long range.
		Hole->SetWorldLocation(Hit.ImpactPoint);
		Hole->SetWorldScale3D(FVector(0.04));
		Holes.Add(Hole);
	}
	return Super::TakeDamage(Damage, Event, EventInstigator, Causer);
}

AShootingRange::AShootingRange()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(10.f);
	Sun->SetRelativeRotation(FRotator(-40.0, 35.0, 0.0));
	Sun->SetAtmosphereSunLight(true);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
}

void AShootingRange::BeginPlay()
{
	Super::BeginPlay();

	auto MakeMaterial = [this](const TCHAR* Surface, double StrengthMPa, double Density, double RicochetDegrees)
	{
		UBallisticPhysicalMaterial* Material = NewObject<UBallisticPhysicalMaterial>(this);
		Material->Surface = Surface;
		Material->BulletStrengthMPa = StrengthMPa;
		Material->BulletDensity = Density;
		Material->RicochetAngleDegrees = RicochetDegrees;
		return Material;
	};
	UBallisticPhysicalMaterial* Dirt = MakeMaterial(TEXT("dirt"), 20.0, 1600.0, 5.0);
	UBallisticPhysicalMaterial* Wood = MakeMaterial(TEXT("wood"), 60.0, 500.0, 5.0);
	UBallisticPhysicalMaterial* Armour = MakeMaterial(TEXT("steel"), 15000.0, 7850.0, 20.0);

	// The ground's surface is 1 m below the origin, where the player starts.
	const double Ground = -1.0;
	AddBlock(TEXT("Ground"), FVector(600.0, 0.0, Ground - 5.0), FVector(1400.0, 300.0, 10.0),
		FLinearColor(0.12f, 0.16f, 0.07f), Dirt);

	const FLinearColor Steel(0.8f, 0.8f, 0.8f);
	struct FTarget
	{
		double Distance, Side, Size;
	};
	for (const FTarget& T : {FTarget{100, -3, 0.3}, FTarget{200, 3, 0.4}, FTarget{300, -8, 0.5}, FTarget{500, 10, 0.75},
			 FTarget{800, -20, 1.0}, FTarget{1000, 22, 1.2}})
	{
		AddBlock(*FString::Printf(TEXT("Steel_%.0fm"), T.Distance), FVector(T.Distance, T.Side, Ground + 1.5),
			FVector(0.02, T.Size, T.Size), Steel, Armour);
	}

	// Shoot through the 10 cm board to hit the plate behind it.
	AddBlock(TEXT("WoodBoard"), FVector(50.0, 0.0, Ground + 1.0), FVector(0.1, 0.8, 0.8),
		FLinearColor(0.35f, 0.18f, 0.06f), Wood);
	AddBlock(TEXT("Steel_BehindBoard"), FVector(52.0, 0.0, Ground + 1.0), FVector(0.02, 1.2, 1.2), Steel, Armour);

	// Each enemy walks between two points and has a concrete wall to hide behind.
	UBallisticPhysicalMaterial* Concrete = MakeMaterial(TEXT("concrete"), 650.0, 2300.0, 10.0);
	// Cover for the player: a low wall to shoot over and a tall one to hide behind.
	AddBlock(TEXT("LowWall"), FVector(1.5, 0.0, Ground + 0.45), FVector(0.3, 3.0, 0.9),
		FLinearColor(0.35f, 0.35f, 0.33f), Concrete);
	AddBlock(TEXT("TallWall"), FVector(1.5, 2.5, Ground + 1.1), FVector(0.3, 2.0, 2.2),
		FLinearColor(0.35f, 0.35f, 0.33f), Concrete);

	struct FEnemy
	{
		double Distance, From, To, Wall;
	};
	for (const FEnemy& E : {FEnemy{150, -16, -8, -20}, FEnemy{320, 14, 26, 32}, FEnemy{450, -45, -28, -52}})
	{
		AddBlock(*FString::Printf(TEXT("Wall_%.0fm"), E.Distance), FVector(E.Distance, E.Wall, Ground + 0.625),
			FVector(0.3, 2.5, 1.25), FLinearColor(0.35f, 0.35f, 0.33f), Concrete);

		auto OnGround = [&](double Behind, double Side)
		{
			return GetActorLocation() + FVector(E.Distance + Behind, Side, Ground + 0.95) * 100.0;
		};
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AEnemySoldier* Enemy = GetWorld()->SpawnActor<AEnemySoldier>(
				OnGround(0.0, E.From), FRotator(0.0, 90.0, 0.0), Params))
		{
			Enemy->SetRoute({OnGround(0.0, E.To), OnGround(0.0, E.From)}, OnGround(1.2, E.Wall));
		}

		// One barrel behind the patrol, and one that can be seen past the wall.
		const double Middle = (E.From + E.To) / 2.0;
		for (const FVector2D& Spot : {FVector2D(2.0, Middle), FVector2D(2.5, E.Wall + FMath::Sign(Middle - E.Wall) * 2.2)})
		{
			AExplodingBarrel* Barrel = GetWorld()->SpawnActor<AExplodingBarrel>(
				OnGround(Spot.X, Spot.Y) - FVector(0.0, 0.0, 51.0), FRotator::ZeroRotator, Params);
			if (Barrel)
			{
				Barrel->Setup(Armour);
			}
		}
	}

	if (UBallisticsSubsystem* Subsystem = GetWorld()->GetSubsystem<UBallisticsSubsystem>())
	{
		Subsystem->SetWind(Wind);
	}
}

ARangeBlock* AShootingRange::AddBlock(const TCHAR* Name, const FVector& CentreMetres, const FVector& SizeMetres,
	const FLinearColor& Colour, UBallisticPhysicalMaterial* Material)
{
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Name = Name;
	Params.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Requested;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector Location = GetActorLocation() + CentreMetres * 100.0;
	ARangeBlock* Block = GetWorld()->SpawnActor<ARangeBlock>(Location, FRotator::ZeroRotator, Params);
	if (Block)
	{
		Block->Setup(SizeMetres, Colour, Material);
	}
	return Block;
}
