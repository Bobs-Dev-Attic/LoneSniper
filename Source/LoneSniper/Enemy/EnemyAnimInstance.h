#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "EnemyAnimInstance.generated.h"

class UAnimSequence;

/** Moves a hand or foot; the two bones above it follow. In the mesh component's space. */
struct FLimbGoal
{
	FName End;
	FVector Target = FVector::ZeroVector;
	/** Direction in which the elbow or knee points. */
	FVector Pole = FVector::ForwardVector;
	/** Ignores Target and holds the end where the clip put it, for feet under lowered hips. */
	bool bKeepInPlace = false;
};

/** Changes made on top of the clip, or of the reference pose when there is no clip. */
struct FPoseAdjustment
{
	FName Hips;
	float HipDrop = 0.f; // cm
	FName Spine;
	FQuat SpineRotation = FQuat::Identity;
	TArray<FLimbGoal, TInlineAllocator<4>> Limbs;
};

/**
 * Loops one clip at a time and crossfades between them, without an Animation Blueprint.
 * Used by enemies and the player; the player also adjusts the pose to hold the rifle.
 */
UCLASS(Transient, NotBlueprintable)
class LONESNIPER_API UEnemyAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Does nothing if the clip is already playing. */
	void PlayLoop(UAnimSequence* Clip, float BlendSeconds = 0.25f);

	/** StartFraction, 0..1, keeps several enemies from moving in unison. */
	void SetStartFraction(float Fraction) { StartFraction = Fraction; }

	void SetAdjustment(const FPoseAdjustment& NewAdjustment) { Adjustment = NewAdjustment; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	friend struct FEnemyAnimProxy;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Current;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Previous;

	FPoseAdjustment Adjustment;
	float CurrentTime = 0.f;
	float PreviousTime = 0.f;
	float Alpha = 1.f; // weight of Current
	float BlendRate = 4.f;
	float StartFraction = 0.f;
};
