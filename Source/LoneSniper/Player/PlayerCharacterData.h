#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PlayerCharacterData.generated.h"

class UAnimSequence;
class USkeletalMesh;

/**
 * The player's look and animations. Only the mesh is required: the hands, back and knees
 * are posed in code, so missing clips just mean less movement. Clips should loop, play in
 * place and use the mesh's skeleton. Content/Python/setup_player.py fills this in.
 */
UCLASS(BlueprintType)
class LONESNIPER_API UPlayerCharacterData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UAnimSequence> Forward;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UAnimSequence> Backward;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UAnimSequence> Left;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UAnimSequence> Right;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UAnimSequence> CrouchIdle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UAnimSequence> CrouchMove;

	/** Lowers the hips during CrouchMove, cm, when that clip stands taller than the crouched player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player", meta = (ClampMin = "0"))
	float CrouchMoveDrop = 20.f;

	/** Turns the mesh to face forwards. -90 suits the mannequin and Mixamo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	float MeshYaw = -90.f;
};
