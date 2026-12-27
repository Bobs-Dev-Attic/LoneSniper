#include "Range/Nature.h"

#include "Ballistics/BallisticPhysicalMaterial.h"
#include "Components/InstancedSkinnedMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "LandscapeProxy.h"
#include "Range/ShootingRange.h"

namespace
{
// Metres, a little inside the edge of the landscape.
const FBox2D Area(FVector2D(-380.0, -980.0), FVector2D(1590.0, 980.0));
}

ANature::ANature()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	auto Sample = [](const TCHAR* Path)
	{
		return TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(
			FString(TEXT("/ProceduralVegetationEditor/SampleAssets/StarterContent/")) + Path));
	};
	Conifer = Sample(TEXT("ConiferTree_01/PVE_Conifer_01.PVE_Conifer_01"));
	Broadleaf = Sample(TEXT("DeciduousTree_01/PVE_Deciduous_Tree_01.PVE_Deciduous_Tree_01"));
	Shrub = Sample(TEXT("Deciduous_Shrub_01/PVE_Deciduous_Shrub_01.PVE_Deciduous_Shrub_01"));
	for (int32 Number = 1; Number <= 4; ++Number)
	{
		RockModels.Emplace(FSoftObjectPath(FString::Printf(TEXT("/Game/Terrain/SM_Rock_%d.SM_Rock_%d"), Number, Number)));
	}
	Tuft = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Terrain/SM_Grass_2.SM_Grass_2")));
}

void ANature::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	bPlaced = false; // the landscape may not be ready yet, so Tick() does it
	SetActorTickEnabled(true);
}

void ANature::BeginPlay()
{
	Super::BeginPlay();
	Scatter();
}

void ANature::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bPlaced)
	{
		Scatter();
	}
	SetActorTickEnabled(false);
}

void ANature::Scatter()
{
	bPlaced = true;
	for (UActorComponent* Component : Placed)
	{
		if (Component)
		{
			Component->DestroyComponent();
		}
	}
	Placed.Reset();
	InView = AShootingRange::GetPlacesInView();

	PlaceTrees(Conifer, Conifers, 3.5, 0.24, 0.55, 1.15, 0);
	PlaceTrees(Broadleaf, BroadleafTrees, 4.2, 0.2, 0.7, 1.25, 1);
	PlaceTrees(Shrub, Shrubs, 2.2, 0.0, 0.4, 1.0, 2);
	PlaceRocks();
	PlaceTufts();
}

bool ANature::FindGround(const FVector2D& Metres, FPlace& Place) const
{
	const FVector Point = GetActorLocation() + FVector(Metres * 100.0, 0.0);
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Point + FVector(0.0, 0.0, 50000.0), Point - FVector(0.0, 0.0, 50000.0),
		FCollisionObjectQueryParams(ECC_WorldStatic));
	for (const FHitResult& Hit : Hits)
	{
		if (Cast<ALandscapeProxy>(Hit.GetActor()))
		{
			Place = {Hit.ImpactPoint, Hit.ImpactNormal};
			return true;
		}
	}
	return false;
}

bool ANature::IsClear(const FVector2D& Metres, double Radius) const
{
	if (Metres.SizeSquared() < FMath::Square(Radius + 9.0)) // the player's hilltop
	{
		return false;
	}
	for (const FVector2D& Target : InView)
	{
		const double Range = Target.Size();
		const FVector2D Direction = Target / Range;
		const double Along = Metres | Direction;
		const double Aside = FMath::Abs(FVector2D::CrossProduct(Direction, Metres));
		// The player moves about, so the lane is wider close by.
		const double Spare = 1.5 + 4.0 * (1.0 - FMath::Clamp(Along / Range, 0.0, 1.0));
		if ((Along > 0.0 && Along < Range && Aside < Radius + Spare)
			|| FVector2D::DistSquared(Metres, Target) < FMath::Square(Radius + 5.0))
		{
			return false;
		}
	}
	return true;
}

void ANature::PlaceTrees(const TSoftObjectPtr<USkeletalMesh>& Model, int32 Count, double Radius, double TrunkRadius,
	double MinScale, double MaxScale, int32 Kind)
{
	USkeletalMesh* Mesh = Model.LoadSynchronous();
	if (!Mesh || Count <= 0)
	{
		UE_CLOG(!Mesh, LogTemp, Warning, TEXT("Nature: %s is missing. Is the Procedural Vegetation Editor plugin on?"),
			*Model.ToString());
		return;
	}
	FRandomStream Random(Seed * 100 + Kind);
	TArray<FTransform> Trees;
	TArray<FTransform> Trunks;
	for (int32 Try = 0; Try < Count * 30 && Trees.Num() < Count; ++Try)
	{
		const FVector2D Spot(Random.FRandRange(Area.Min.X, Area.Max.X), Random.FRandRange(Area.Min.Y, Area.Max.Y));
		// Woods with clearings between them; the broadleaf trees keep to other places than the conifers.
		const FVector2D Shift(Seed * 13.7 + (Kind == 1 ? 40.0 : 0.0), 7.3);
		const float Wood = FMath::PerlinNoise2D(Spot / 130.0 + Shift) + 0.5f * FMath::PerlinNoise2D(Spot / 45.0 + Shift);
		if (Wood < Random.FRandRange(-0.25f, 0.45f))
		{
			continue;
		}
		const double Scale = Random.FRandRange(MinScale, MaxScale);
		FPlace Place;
		if (!IsClear(Spot, Radius * Scale) || !FindGround(Spot, Place) || Place.Normal.Z < 0.8) // up to 37 degrees
		{
			continue;
		}
		const FQuat Turn = FRotator(Random.FRandRange(-3.f, 3.f), Random.FRandRange(0.f, 360.f), 0.0).Quaternion();
		const FVector Foot = Place.Location - FVector(0.0, 0.0, 12.0 * Scale);
		Trees.Emplace(Turn, Foot, FVector(Scale));
		// The engine's cylinder is 1 m wide and 1 m tall, around its centre.
		constexpr double TrunkHeight = 7.0;
		Trunks.Emplace(Turn, Foot + Turn.RotateVector(FVector(0.0, 0.0, TrunkHeight * 50.0 * Scale)),
			FVector(TrunkRadius * 2.0, TrunkRadius * 2.0, TrunkHeight) * Scale);
	}

	UInstancedSkinnedMeshComponent* Component = NewObject<UInstancedSkinnedMeshComponent>(this, NAME_None, RF_Transient);
	Component->SetupAttachment(RootComponent);
	Component->SetSkinnedAssetAndUpdate(Mesh);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->RegisterComponent();
	TArray<int32> Still;
	Still.SetNumZeroed(Trees.Num());
	Component->AddInstances(Trees, Still, false, true);
	Placed.Add(Component);

	// The trees have no collision of their own, so bullets and people meet a hidden post.
	if (TrunkRadius > 0.0)
	{
		UStaticMesh* Post = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UBallisticPhysicalMaterial* Wood = NewObject<UBallisticPhysicalMaterial>(this);
		Wood->Surface = TEXT("wood");
		Wood->BulletStrengthMPa = 60.0;
		Wood->BulletDensity = 600.0;
		Wood->RicochetAngleDegrees = 5.0;
		if (UInstancedStaticMeshComponent* Posts = AddInstances(Post, Trunks, Wood))
		{
			Posts->SetVisibility(false);
			Posts->SetCastShadow(false);
		}
	}
}

void ANature::PlaceRocks()
{
	UBallisticPhysicalMaterial* Stone = NewObject<UBallisticPhysicalMaterial>(this);
	Stone->Surface = TEXT("concrete");
	Stone->BulletStrengthMPa = 1200.0;
	Stone->BulletDensity = 2600.0;
	Stone->RicochetAngleDegrees = 20.0;

	FRandomStream Random(Seed * 100 + 10);
	for (const TSoftObjectPtr<UStaticMesh>& Model : RockModels)
	{
		UStaticMesh* Mesh = Model.LoadSynchronous();
		TArray<FTransform> Transforms;
		const int32 Count = Rocks / RockModels.Num();
		for (int32 Try = 0; Mesh && Try < Count * 30 && Transforms.Num() < Count; ++Try)
		{
			const FVector2D Spot(Random.FRandRange(Area.Min.X, Area.Max.X), Random.FRandRange(Area.Min.Y, Area.Max.Y));
			// Many stones and few boulders, in groups.
			const double Scale = 0.35 + 3.2 * FMath::Pow(Random.FRand(), 5.f);
			FPlace Place;
			if (FMath::PerlinNoise2D(Spot / 60.0 + FVector2D(3.1, Seed * 5.9)) < Random.FRandRange(-0.3f, 0.5f)
				|| !IsClear(Spot, 0.6 * Scale) || !FindGround(Spot, Place))
			{
				continue;
			}
			const FQuat Turn = FQuat::FindBetweenNormals(FVector::UpVector, Place.Normal)
				* FRotator(Random.FRandRange(-15.f, 15.f), Random.FRandRange(0.f, 360.f), Random.FRandRange(-15.f, 15.f)).Quaternion();
			Transforms.Emplace(Turn, Place.Location + Place.Normal * 8.0 * Scale, FVector(Scale)); // well sunk in
		}
		AddInstances(Mesh, Transforms, Stone);
	}
}

void ANature::PlaceTufts()
{
	FRandomStream Random(Seed * 100 + 20);
	TArray<FTransform> Transforms;
	for (const FVector2D& Target : InView)
	{
		for (int32 Index = 0; Index < TuftsPerTarget; ++Index)
		{
			const double Angle = Random.FRandRange(0.f, UE_TWO_PI);
			const FVector2D Spot = Target + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 22.0 * FMath::Sqrt(Random.FRand());
			FPlace Place;
			if (Spot.Size() > 60.0 && FMath::PerlinNoise2D(Spot / 3.0) > Random.FRandRange(-0.6f, 0.3f) && FindGround(Spot, Place))
			{
				Transforms.Emplace(FRotator(0.0, Random.FRandRange(0.f, 360.f), 0.0), Place.Location, FVector(Random.FRandRange(0.7f, 1.2f)));
			}
		}
	}
	if (UInstancedStaticMeshComponent* Component = AddInstances(Tuft.LoadSynchronous(), Transforms))
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
	}
}

UInstancedStaticMeshComponent* ANature::AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Transforms,
	UPhysicalMaterial* Material)
{
	if (!Mesh || Transforms.IsEmpty())
	{
		return nullptr;
	}
	UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
	Component->SetupAttachment(RootComponent);
	Component->SetStaticMesh(Mesh);
	Component->SetCollisionProfileName(TEXT("BlockAll"));
	Component->SetPhysMaterialOverride(Material); // instances only take it before they are made
	Component->RegisterComponent();
	Component->AddInstances(Transforms, false, true);
	Placed.Add(Component);
	return Component;
}
