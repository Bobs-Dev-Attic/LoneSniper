#include "Range/ShootingRange.h"

#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Ballistics/BallisticsSubsystem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/EnemySoldier.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "LandscapeProxy.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Range/ExplodingBarrel.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// Metres. Terrain/make_heightmap.py checks that the hills hide none of these.
struct FTarget
{
	double Distance, Side, Size;
};
constexpr FTarget Targets[] = {{100, -3, 0.3}, {200, 3, 0.4}, {300, -8, 0.5}, {500, 10, 0.75}, {800, -20, 1.0}, {1000, 22, 1.2}};

struct FEnemy
{
	double Distance, From, To, Wall; // patrols between two points and hides behind the wall
};
constexpr FEnemy Enemies[] = {{150, -16, -8, -20}, {320, 14, 26, 32}, {450, -45, -28, -52}};
}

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

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->FogDensity = 0.004f;
	Fog->FogHeightFalloff = 0.02f;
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

	if (!TActorIterator<ALandscapeProxy>(GetWorld()))
	{
		// The field's surface is 1 m below the origin, where the player starts.
		AddBlock(TEXT("Ground"), FVector(600.0, 0.0, -6.0), FVector(1400.0, 300.0, 10.0),
			FLinearColor(0.12f, 0.16f, 0.07f), Dirt);
	}
	// Bottom is above the ground. Walls reach below it, for slopes.
	auto Stand = [&](const TCHAR* Name, double X, double Y, double Bottom, const FVector& Size,
		const FLinearColor& Colour, UBallisticPhysicalMaterial* Material)
	{
		AddBlock(Name, FVector(X, Y, FindGround(X, Y) + Bottom + Size.Z / 2.0), Size, Colour, Material);
	};

	const FLinearColor Steel(0.8f, 0.8f, 0.8f);
	for (const FTarget& T : Targets)
	{
		Stand(*FString::Printf(TEXT("Steel_%.0fm"), T.Distance), T.Distance, T.Side, 1.5 - T.Size / 2.0,
			FVector(0.02, T.Size, T.Size), Steel, Armour);
	}

	// Shoot through the 10 cm board to hit the plate behind it.
	Stand(TEXT("WoodBoard"), 50.0, 0.0, 0.9, FVector(0.1, 0.8, 0.8),
		FLinearColor(0.35f, 0.18f, 0.06f), Wood);
	Stand(TEXT("Steel_BehindBoard"), 52.0, 0.0, 0.7, FVector(0.02, 1.2, 1.2), Steel, Armour);

	// Each enemy walks between two points and has a concrete wall to hide behind.
	UBallisticPhysicalMaterial* Concrete = MakeMaterial(TEXT("concrete"), 650.0, 2300.0, 10.0);
	// Cover for the player: a low wall to shoot over and a tall one to hide behind.
	Stand(TEXT("LowWall"), 1.5, 0.0, -0.6, FVector(0.3, 3.0, 1.5),
		FLinearColor(0.35f, 0.35f, 0.33f), Concrete);
	Stand(TEXT("TallWall"), 1.5, 2.5, -0.6, FVector(0.3, 2.0, 2.8),
		FLinearColor(0.35f, 0.35f, 0.33f), Concrete);

	for (const FEnemy& E : Enemies)
	{
		Stand(*FString::Printf(TEXT("Wall_%.0fm"), E.Distance), E.Distance, E.Wall, -0.8,
			FVector(0.3, 2.5, 2.05), FLinearColor(0.35f, 0.35f, 0.33f), Concrete);

		auto OnGround = [&](double Behind, double Side)
		{
			const double X = E.Distance + Behind;
			return GetActorLocation() + FVector(X, Side, FindGround(X, Side) + 0.95) * 100.0;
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

TArray<FVector2D> AShootingRange::GetPlacesInView()
{
	TArray<FVector2D> Places = {FVector2D(50.0, 0.0)};
	for (const FTarget& T : Targets)
	{
		Places.Emplace(T.Distance, T.Side);
	}
	for (const FEnemy& E : Enemies)
	{
		const double Low = FMath::Min3(E.From, E.To, E.Wall) - 2.0;
		const double High = FMath::Max3(E.From, E.To, E.Wall) + 2.0;
		for (double Side = Low; Side <= High; Side += 3.0)
		{
			Places.Emplace(E.Distance, Side);
		}
	}
	return Places;
}

double AShootingRange::FindGround(double X, double Y) const
{
	const FVector Point = GetActorLocation() + FVector(X, Y, 0.0) * 100.0;
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Point + FVector(0.0, 0.0, 50000.0), Point - FVector(0.0, 0.0, 50000.0),
		FCollisionObjectQueryParams(ECC_WorldStatic));
	for (const FHitResult& Hit : Hits)
	{
		if (Cast<ALandscapeProxy>(Hit.GetActor()))
		{
			return (Hit.ImpactPoint.Z - GetActorLocation().Z) / 100.0;
		}
	}
	return -1.0; // the flat field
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
