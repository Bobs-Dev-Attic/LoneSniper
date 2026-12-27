#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Nature.generated.h"

class UInstancedStaticMeshComponent;
class UPhysicalMaterial;
class USkeletalMesh;
class UStaticMesh;

/**
 * Scatters trees, shrubs and rocks over the landscape, never where they would hide a target or
 * an enemy from the player's hill. Nothing is saved: they are placed again on whatever ground there
 * is when the map opens and when the game starts. The short grass comes from the landscape's material.
 */
UCLASS()
class LONESNIPER_API ANature : public AActor
{
	GENERATED_BODY()

public:
	ANature();

	/** Places everything again. Use it after sculpting the landscape. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Nature")
	void Scatter();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

protected:
	virtual void BeginPlay() override;

	/** A different number gives a different arrangement. */
	UPROPERTY(EditAnywhere, Category = "Nature")
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, Category = "Nature", meta = (ClampMin = "0", ClampMax = "20000"))
	int32 Conifers = 2600;

	UPROPERTY(EditAnywhere, Category = "Nature", meta = (ClampMin = "0", ClampMax = "20000"))
	int32 BroadleafTrees = 900;

	UPROPERTY(EditAnywhere, Category = "Nature", meta = (ClampMin = "0", ClampMax = "20000"))
	int32 Shrubs = 2200;

	UPROPERTY(EditAnywhere, Category = "Nature", meta = (ClampMin = "0", ClampMax = "20000"))
	int32 Rocks = 1800;

	/** Tufts around each target and enemy, where the landscape's own grass is too far away to be drawn. */
	UPROPERTY(EditAnywhere, Category = "Nature", meta = (ClampMin = "0", ClampMax = "5000"))
	int32 TuftsPerTarget = 900;

	/** These three come with Unreal's Procedural Vegetation Editor plugin; anything missing is left out. */
	UPROPERTY(EditAnywhere, Category = "Nature|Models")
	TSoftObjectPtr<USkeletalMesh> Conifer;

	UPROPERTY(EditAnywhere, Category = "Nature|Models")
	TSoftObjectPtr<USkeletalMesh> Broadleaf;

	UPROPERTY(EditAnywhere, Category = "Nature|Models")
	TSoftObjectPtr<USkeletalMesh> Shrub;

	UPROPERTY(EditAnywhere, Category = "Nature|Models")
	TArray<TSoftObjectPtr<UStaticMesh>> RockModels;

	UPROPERTY(EditAnywhere, Category = "Nature|Models")
	TSoftObjectPtr<UStaticMesh> Tuft;

private:
	struct FPlace
	{
		FVector Location; // on the ground, world
		FVector Normal;
	};

	bool FindGround(const FVector2D& Metres, FPlace& Place) const;
	/** False where something this wide (radius) would stand in the player's view or an enemy's way. */
	bool IsClear(const FVector2D& Metres, double Radius) const;
	void PlaceTrees(const TSoftObjectPtr<USkeletalMesh>& Model, int32 Count, double Radius, double TrunkRadius,
		double MinScale, double MaxScale, int32 Kind);
	void PlaceRocks();
	void PlaceTufts();
	UInstancedStaticMeshComponent* AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Transforms,
		UPhysicalMaterial* Material = nullptr);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UActorComponent>> Placed;

	TArray<FVector2D> InView; // metres from the player's start
	bool bPlaced = false;
};
