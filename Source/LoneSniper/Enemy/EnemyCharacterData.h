#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EnemyCharacterData.generated.h"

class UAnimSequence;
class USkeletalMesh;

/**
 * An enemy's look and animations. Works with any humanoid (mannequin, Mixamo,
 * MetaHuman) as long as the clips use the same skeleton as the mesh. Clips should
 * loop and play in place. Content/Python/setup_enemy.py can fill this in.
 */
UCLASS(BlueprintType)
class LONESNIPER_API UEnemyCharacterData : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Needs a physics asset, for hit detection and ragdoll. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UAnimSequence> Walk;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UAnimSequence> Run;

	/** Played while hiding. Idle is used when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UAnimSequence> Cover;

	/** Played while shooting. Idle is used when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UAnimSequence> Aim;

	/** One is picked at random when a body shot kills. Without any, the enemy goes limp at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TArray<TObjectPtr<UAnimSequence>> Deaths;

	/** Head shot from behind while standing. When empty the enemy goes limp at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UAnimSequence> HeadshotBack;

	/** Head shot from the front while crouching in cover. When empty the enemy goes limp at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UAnimSequence> HeadshotCrouching;

	/** Bone that holds the rifle. Found automatically for the mannequin and Mixamo when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	FName HandBone;

	/** cm/s. Match these to the clips; if the feet slide, adjust here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "1"))
	float WalkSpeed = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "1"))
	float RunSpeed = 400.f;

	/** Turns the mesh to face forwards. -90 suits the mannequin and Mixamo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	float MeshYaw = -90.f;
};
