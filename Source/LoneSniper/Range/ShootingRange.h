#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShootingRange.generated.h"

class UBallisticPhysicalMaterial;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInterface;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** A box that records bullet holes. */
UCLASS()
class LONESNIPER_API ARangeBlock : public AActor
{
	GENERATED_BODY()

public:
	ARangeBlock();

	/** SizeMetres is depth (along X), width, height. */
	void Setup(const FVector& SizeMetres, const FLinearColor& Colour, UBallisticPhysicalMaterial* Material);

	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Range")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> HoleMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Holes;
};

/**
 * Test range built from engine shapes, facing +X: steel from 100 to 1000 m and a wood board.
 * Everything stands on the level's landscape, or on a flat field if there is none.
 */
UCLASS()
class LONESNIPER_API AShootingRange : public AActor
{
	GENERATED_BODY()

public:
	AShootingRange();

	/** What the player must be able to see from the start: metres ahead and to the right. */
	static TArray<FVector2D> GetPlacesInView();

	/** Direction the air moves, m/s. */
	UPROPERTY(EditAnywhere, Category = "Range")
	FVector Wind = FVector(0.0, 3.0, 0.0);

protected:
	virtual void BeginPlay() override;

private:
	/** Height of the ground above this actor, metres. */
	double FindGround(double X, double Y) const;

	ARangeBlock* AddBlock(const TCHAR* Name, const FVector& CentreMetres, const FVector& SizeMetres,
		const FLinearColor& Colour, UBallisticPhysicalMaterial* Material);

	UPROPERTY(VisibleAnywhere, Category = "Range")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, Category = "Range")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category = "Range")
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	/** Haze, which also hides the edge of the terrain. */
	UPROPERTY(VisibleAnywhere, Category = "Range")
	TObjectPtr<UExponentialHeightFogComponent> Fog;
};
