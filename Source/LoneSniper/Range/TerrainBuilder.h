#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TerrainBuilder.generated.h"

class UMaterialInterface;
class UPhysicalMaterial;

/** Editor only: does what Python cannot. Used by Content/Python/setup_terrain.py. */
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
};
