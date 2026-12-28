#pragma once

#include "CoreMinimal.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "BallisticPhysicalMaterial.generated.h"

/**
 * Physical material that also says how it resists bullets. Assign it to a mesh or
 * material like any other physical material. Values are tuned for gameplay.
 * Rough strengths (MPa): flesh 1, dirt 20, wood 60, concrete 650, mild steel 5500,
 * armour steel 15000.
 */
UCLASS(BlueprintType)
class LONESNIPER_API UBallisticPhysicalMaterial : public UPhysicalMaterial
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ballistics", meta = (ClampMin = "0.1"))
	double BulletStrengthMPa = 650.0;

	/** kg/m^3 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ballistics", meta = (ClampMin = "1"))
	double BulletDensity = 2300.0;

	/** Hits shallower than this angle to the surface ricochet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ballistics", meta = (ClampMin = "0", ClampMax = "45"))
	double RicochetAngleDegrees = 10.0;

	/** Fraction of energy along the surface kept after a ricochet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ballistics", meta = (ClampMin = "0", ClampMax = "1"))
	double RicochetEnergy = 0.5;

	/** What a hit sounds like: dirt, wood, concrete, steel or flesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ballistics")
	FName Surface = TEXT("concrete");

	static UBallisticPhysicalMaterial* MakeFlesh(UObject* Outer)
	{
		UBallisticPhysicalMaterial* Flesh = NewObject<UBallisticPhysicalMaterial>(Outer);
		Flesh->BulletStrengthMPa = 1.0;
		Flesh->BulletDensity = 1060.0;
		Flesh->RicochetAngleDegrees = 0.0;
		Flesh->Surface = TEXT("flesh");
		return Flesh;
	}
};
