#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExplodingBarrel.generated.h"

class UBallisticPhysicalMaterial;
class UPointLightComponent;
class UStaticMeshComponent;

/** Blows up when shot or caught in another blast. Walls protect whoever is behind them. */
UCLASS()
class LONESNIPER_API AExplodingBarrel : public AActor
{
	GENERATED_BODY()

public:
	AExplodingBarrel();

	void Setup(UBallisticPhysicalMaterial* Material);

	/** At the centre of the blast; an unhurt enemy has 100. */
	UPROPERTY(EditAnywhere, Category = "Barrel")
	float Damage = 250.f;

	/** Full damage within this distance, metres. */
	UPROPERTY(EditAnywhere, Category = "Barrel")
	float InnerRadius = 2.f;

	/** No damage beyond this distance, metres. */
	UPROPERTY(EditAnywhere, Category = "Barrel")
	float OuterRadius = 9.f;

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;

private:
	void Explode();

	struct FPuff
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FVector Velocity;
		float Size; // metres
		float Start; // seconds after the explosion
		float Life; // seconds
	};

	UPROPERTY(VisibleAnywhere, Category = "Barrel")
	TObjectPtr<UStaticMeshComponent> Drum;

	UPROPERTY(VisibleAnywhere, Category = "Barrel")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(VisibleAnywhere, Category = "Barrel")
	TArray<TObjectPtr<UStaticMeshComponent>> Fire;

	UPROPERTY(VisibleAnywhere, Category = "Barrel")
	TArray<TObjectPtr<UStaticMeshComponent>> Smoke;

	UPROPERTY(Transient)
	TWeakObjectPtr<AController> Shooter;

	TArray<FPuff> Puffs;
	bool bLit = false; // about to explode
	float Age = 0.f; // seconds since the explosion
};
