#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TerrainBuilder.generated.h"

class UMaterialInterface;
class UPhysicalMaterial;
class UStaticMesh;

/** Editor only: does what Python cannot. Used by setup_terrain.py and setup_nature.py in Content/Python. */
UCLASS()
class LONESNIPER_API UTerrainBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Creates or updates a ballistic material for soil and saves nothing. */
	UFUNCTION(BlueprintCallable, Category = "Terrain")
	static UPhysicalMaterial* MakeDirt(const FString& Package);

	/** Fills the open level with a landscape, the range and a player start. False if the file is not usable. */
	UFUNCTION(BlueprintCallable, Category = "Terrain")
	static bool BuildLevel(const FString& HeightFile, UMaterialInterface* Material, UPhysicalMaterial* Dirt);

	/** Turns on Nanite. Rocks also get a collision shape that follows them closely. */
	UFUNCTION(BlueprintCallable, Category = "Terrain")
	static void PrepareProp(UStaticMesh* Mesh, bool bRock);

	/** Adds the trees and rocks to the open level. False if it already has them. */
	UFUNCTION(BlueprintCallable, Category = "Terrain")
	static bool AddNature();
};
