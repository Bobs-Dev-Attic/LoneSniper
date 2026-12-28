#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "EnemyAnimInstance.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;

/** Moves a hand or foot; the two bones above it follow. In the mesh component's space. */
struct FLimbGoal
{
	FName End;
	FVector Target = FVector::ZeroVector;
	/** Direction in which the elbow or knee points. */
	FVector Pole = FVector::ForwardVector;
	/** Ignores Target and holds the end where the clip put it, for feet under lowered hips. */
	bool bKeepInPlace = false;
	/** 0 leaves the end where the clip put it, 1 moves it all the way to Target. */
	float Alpha = 1.f;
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
	/** First bone whose name ends with either text: Mixamo (mixamorig:Head) or Unreal (head). */
	static FName FindBone(const USkeletalMesh& Mesh, const TCHAR* Mixamo, const TCHAR* Unreal);

	/**
	 * Turns the mesh into a ragdoll. Joints already bent past their limits, as elbows and knees
	 * are in rifle poses, get wider limits: they would snap back and throw the body metres away.
	 */
	static void StartRagdoll(USkeletalMeshComponent& Mesh);

	/** Throws a ragdoll away from a blast, tumbling as one piece so the joints are not strained. Strength is 0..1. */
	static void ThrowRagdoll(USkeletalMeshComponent& Mesh, const FVector& Blast, float Strength);

	/** How the rifle is turned relative to the right hand at the start of a clip that begins with both hands on it. */
	static FQuat RifleInHand(const UAnimSequence& Clip, FName RightHand, FName LeftHand);

	/** Does nothing if the clip is already playing. */
	void PlayLoop(UAnimSequence* Clip, float BlendSeconds = 0.25f);

	/** Plays from the start and holds the last frame. */
	void PlayOnce(UAnimSequence* Clip, float BlendSeconds = 0.15f);

	/** Plays once, in Seconds, on Bone and everything above it, while the rest of the body carries on with its clip. */
	void PlayUpperBody(UAnimSequence* Clip, FName Bone, float Seconds);

	/** 0 when no upper body clip is playing; ramps at its start and end. */
	float GetUpperBodyWeight() const;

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

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Upper;

	FName UpperBone;
	float UpperTime = 0.f; // seconds since it started, out of UpperSeconds
	float UpperSeconds = 0.f;

	FPoseAdjustment Adjustment;
	float CurrentTime = 0.f;
	float PreviousTime = 0.f;
	float Alpha = 1.f; // weight of Current
	float BlendRate = 4.f;
	float StartFraction = 0.f;
	bool bLoop = true; // Current; Previous always loops
};
