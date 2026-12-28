#include "Enemy/EnemyAnimInstance.h"

#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "TwoBoneIK.h"

/** Copy of the playback state that the animation worker thread can read safely. */
struct FEnemyAnimProxy : public FAnimInstanceProxy
{
	explicit FEnemyAnimProxy(UAnimInstance* Instance)
		: FAnimInstanceProxy(Instance)
	{
	}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const UEnemyAnimInstance* Enemy = CastChecked<UEnemyAnimInstance>(Instance);
		Current = Enemy->Current;
		Previous = Enemy->Previous;
		CurrentTime = Enemy->CurrentTime;
		PreviousTime = Enemy->PreviousTime;
		Alpha = Enemy->Alpha;
		Adjustment = Enemy->Adjustment;
		UpperWeight = Enemy->GetUpperBodyWeight();
		Upper = UpperWeight > 0.f ? Enemy->Upper.Get() : nullptr;
		UpperBone = Enemy->UpperBone;
		UpperClipTime = Upper ? Enemy->UpperTime / Enemy->UpperSeconds * Upper->GetPlayLength() : 0.f;
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		const bool bHasClip = EvaluateClips(Output);
		if (bHasClip && Upper)
		{
			AddUpperBody(Output);
		}
		if (Adjustment.Limbs.IsEmpty())
		{
			return bHasClip;
		}
		if (!bHasClip)
		{
			Output.ResetToRefPose();
		}
		Adjust(Output.Pose);
		return true;
	}

private:
	bool EvaluateClips(FPoseContext& Output) const
	{
		if (!Current)
		{
			return false; // reference pose
		}
		if (!Previous || Alpha >= 1.f)
		{
			Sample(*Current, CurrentTime, Output);
			return true;
		}
		FPoseContext From(Output);
		FPoseContext To(Output);
		Sample(*Previous, PreviousTime, From);
		Sample(*Current, CurrentTime, To);
		const FAnimationPoseData FromData(From);
		const FAnimationPoseData ToData(To);
		FAnimationPoseData OutputData(Output);
		FAnimationRuntime::BlendTwoPosesTogether(FromData, ToData, 1.f - Alpha, OutputData);
		return true;
	}

	void AddUpperBody(FPoseContext& Output) const
	{
		FPoseContext Over(Output);
		Sample(*Upper, UpperClipTime, Over);
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(UpperBone);
		const FCompactPoseBoneIndex Root = MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE)
			: Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
		if (!Root.IsValid())
		{
			return;
		}
		// The clips turn the hips differently, so match the direction the chest faces, not its angle to the hips.
		FQuat Below = FQuat::Identity;
		FQuat BelowOver = FQuat::Identity;
		for (FCompactPoseBoneIndex Bone = Bones.GetParentBoneIndex(Root); Bone.IsValid(); Bone = Bones.GetParentBoneIndex(Bone))
		{
			Below = Output.Pose[Bone].GetRotation() * Below;
			BelowOver = Over.Pose[Bone].GetRotation() * BelowOver;
		}
		TBitArray<> Above(false, Output.Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex()) // parents come first
		{
			const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone);
			if (Bone != Root && !(Parent.IsValid() && Above[Parent.GetInt()]))
			{
				continue;
			}
			Above[Bone.GetInt()] = true;
			FQuat Rotation = Over.Pose[Bone].GetRotation();
			if (Bone == Root)
			{
				Rotation = Below.Inverse() * BelowOver * Rotation;
			}
			Output.Pose[Bone].SetRotation(FQuat::Slerp(Output.Pose[Bone].GetRotation(), Rotation, UpperWeight).GetNormalized());
		}
	}

	void Adjust(FCompactPose& Pose) const
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		auto Find = [&Bones](FName Name)
		{
			const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
			return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE)
									   : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
		};
		FCSPose<FCompactPose> Space;
		Space.InitPose(Pose);

		TArray<FTransform, TInlineAllocator<4>> Ends; // before the hips move
		for (const FLimbGoal& Limb : Adjustment.Limbs)
		{
			const FCompactPoseBoneIndex End = Find(Limb.End);
			Ends.Add(End.IsValid() ? Space.GetComponentSpaceTransform(End) : FTransform::Identity);
		}
		const FCompactPoseBoneIndex Hips = Find(Adjustment.Hips);
		if (Hips.IsValid())
		{
			FTransform Moved = Space.GetComponentSpaceTransform(Hips);
			Moved.AddToTranslation(FVector(0.0, 0.0, -Adjustment.HipDrop));
			const FBoneTransform Change(Hips, Moved);
			Space.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
		}
		const FCompactPoseBoneIndex Spine = Find(Adjustment.Spine);
		if (Spine.IsValid())
		{
			FTransform Bent = Space.GetComponentSpaceTransform(Spine);
			Bent.SetRotation(Adjustment.SpineRotation * Bent.GetRotation());
			const FBoneTransform Change(Spine, Bent);
			Space.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
		}
		for (int32 Index = 0; Index < Adjustment.Limbs.Num(); ++Index)
		{
			SolveLimb(Space, Find(Adjustment.Limbs[Index].End), Adjustment.Limbs[Index], Ends[Index]);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Space, Pose);
	}

	static void SolveLimb(FCSPose<FCompactPose>& Space, FCompactPoseBoneIndex End, const FLimbGoal& Limb, const FTransform& Before)
	{
		const FBoneContainer& Bones = Space.GetPose().GetBoneContainer();
		const FCompactPoseBoneIndex Joint = End.IsValid() ? Bones.GetParentBoneIndex(End) : End;
		const FCompactPoseBoneIndex Root = Joint.IsValid() ? Bones.GetParentBoneIndex(Joint) : Joint;
		if (!Root.IsValid())
		{
			return;
		}
		FTransform RootPose = Space.GetComponentSpaceTransform(Root);
		FTransform JointPose = Space.GetComponentSpaceTransform(Joint);
		FTransform EndPose = Space.GetComponentSpaceTransform(End);
		const FQuat Wrist = JointPose.GetRotation().Inverse() * EndPose.GetRotation();
		const FVector Target = Limb.bKeepInPlace ? Before.GetLocation()
			: FMath::Lerp(EndPose.GetLocation(), Limb.Target, static_cast<double>(Limb.Alpha));
		const FVector Pole = (RootPose.GetLocation() + Target) * 0.5 + Limb.Pole * 100.0;
		AnimationCore::SolveTwoBoneIK(RootPose, JointPose, EndPose, Pole, Target, false, 1.0, 1.0);
		EndPose.SetRotation(Limb.bKeepInPlace ? Before.GetRotation() : JointPose.GetRotation() * Wrist);
		const FBoneTransform Changes[] = {{Root, RootPose}, {Joint, JointPose}, {End, EndPose}};
		Space.LocalBlendCSBoneTransforms(MakeArrayView(Changes), 1.f);
	}

	static void Sample(const UAnimSequence& Clip, float Time, FPoseContext& Pose)
	{
		FAnimationPoseData Data(Pose);
		Clip.GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Time), false, FDeltaTimeRecord(), true));
	}

	FPoseAdjustment Adjustment;
	const UAnimSequence* Current = nullptr;
	const UAnimSequence* Previous = nullptr;
	const UAnimSequence* Upper = nullptr;
	FName UpperBone;
	float UpperWeight = 0.f;
	float UpperClipTime = 0.f;
	float CurrentTime = 0.f;
	float PreviousTime = 0.f;
	float Alpha = 1.f;
};

FName UEnemyAnimInstance::FindBone(const USkeletalMesh& Mesh, const TCHAR* Mixamo, const TCHAR* Unreal)
{
	const FReferenceSkeleton& Skeleton = Mesh.GetRefSkeleton();
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		const FString Name = Skeleton.GetBoneName(Index).ToString();
		if (Name.EndsWith(Mixamo) || Name.EndsWith(Unreal))
		{
			return Skeleton.GetBoneName(Index);
		}
	}
	return NAME_None;
}

void UEnemyAnimInstance::StartRagdoll(USkeletalMeshComponent& Mesh)
{
	for (FConstraintInstance* Joint : Mesh.Constraints)
	{
		if (!Joint)
		{
			continue;
		}
		auto Widen = [](float Limit, float Current)
		{
			return FMath::Min(180.f, FMath::Max(Limit, FMath::Abs(FMath::RadiansToDegrees(Current)) + 10.f));
		};
		if (Joint->GetAngularSwing1Motion() != ACM_Free)
		{
			Joint->SetAngularSwing1Limit(ACM_Limited, Widen(Joint->GetAngularSwing1Limit(), Joint->GetCurrentSwing1()));
		}
		if (Joint->GetAngularSwing2Motion() != ACM_Free)
		{
			Joint->SetAngularSwing2Limit(ACM_Limited, Widen(Joint->GetAngularSwing2Limit(), Joint->GetCurrentSwing2()));
		}
		if (Joint->GetAngularTwistMotion() != ACM_Free)
		{
			Joint->SetAngularTwistLimit(ACM_Limited, Widen(Joint->GetAngularTwistLimit(), Joint->GetCurrentTwist()));
		}
	}
	Mesh.SetCollisionProfileName(TEXT("Ragdoll"));
	Mesh.SetSimulatePhysics(true);
	for (FBodyInstance* Part : Mesh.Bodies)
	{
		if (Part)
		{
			Part->LinearDamping = 0.5f;
			Part->AngularDamping = 8.f; // calms the limbs; some still jerk after a head shot
			Part->UpdateDampingProperties();
		}
	}
	Mesh.WakeAllRigidBodies();
}

void UEnemyAnimInstance::ThrowRagdoll(USkeletalMeshComponent& Mesh, const FVector& Blast, float Strength)
{
	const FVector Centre = Mesh.Bounds.Origin;
	const FVector Away = (Centre - Blast).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const float Speed = FMath::Lerp(200.f, 750.f, Strength); // cm/s
	const FVector Velocity = Away * Speed + FVector(0.0, 0.0, Speed * 0.75);
	// The feet are blown out from under the body, or over its head.
	const FVector Spin = FVector::CrossProduct(FVector::UpVector, Away) * FMath::FRandRange(-3.f, 3.f)
		+ FVector::UpVector * FMath::FRandRange(-2.f, 2.f); // rad/s
	for (FBodyInstance* Part : Mesh.Bodies)
	{
		if (Part && Part->IsInstanceSimulatingPhysics())
		{
			const FVector Arm = Part->GetUnrealWorldTransform().GetLocation() - Centre;
			Part->SetLinearVelocity(Velocity + FVector::CrossProduct(Spin, Arm), false);
			Part->SetAngularVelocityInRadians(Spin, false);
		}
	}
}

FQuat UEnemyAnimInstance::RifleInHand(const UAnimSequence& Clip, FName RightHand, FName LeftHand)
{
	const FReferenceSkeleton& Skeleton = Clip.GetSkeleton()->GetReferenceSkeleton();
	auto AtStart = [&](FName Name)
	{
		FTransform Pose = FTransform::Identity;
		for (int32 Bone = Skeleton.FindBoneIndex(Name); Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		{
			FTransform Local = Skeleton.GetRefBonePose()[Bone];
			Clip.GetBoneTransform(Local, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(0.0), false);
			Pose = Pose * Local;
		}
		return Pose;
	};
	const FTransform Right = AtStart(RightHand);
	const FVector Along = AtStart(LeftHand).GetLocation() - Right.GetLocation();
	return Right.GetRotation().Inverse() * Along.ToOrientationQuat();
}

void UEnemyAnimInstance::PlayLoop(UAnimSequence* Clip, float BlendSeconds)
{
	if (!Clip || Clip == Current)
	{
		return;
	}
	if (!Previous || Alpha >= 0.5f) // else Previous is still most of what shows: blend from that
	{
		Previous = Current;
		PreviousTime = CurrentTime;
	}
	Current = Clip;
	CurrentTime = StartFraction * Clip->GetPlayLength();
	bLoop = true;
	Alpha = Previous ? 0.f : 1.f;
	BlendRate = 1.f / FMath::Max(BlendSeconds, 0.01f);
}

void UEnemyAnimInstance::PlayOnce(UAnimSequence* Clip, float BlendSeconds)
{
	PlayLoop(Clip, BlendSeconds);
	CurrentTime = 0.f;
	bLoop = false;
	Upper = nullptr;
}

void UEnemyAnimInstance::PlayUpperBody(UAnimSequence* Clip, FName Bone, float Seconds)
{
	Upper = Clip;
	UpperBone = Bone;
	UpperTime = 0.f;
	UpperSeconds = Seconds;
}

float UEnemyAnimInstance::GetUpperBodyWeight() const
{
	constexpr float Blend = 0.25f; // seconds
	return Upper ? FMath::SmoothStep(0.f, 1.f, FMath::Min(UpperTime, UpperSeconds - UpperTime) / Blend) : 0.f;
}

void UEnemyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	auto Advance = [DeltaSeconds](const UAnimSequence* Clip, float& Time, bool bLooping)
	{
		if (Clip && Clip->GetPlayLength() > 0.f)
		{
			Time += DeltaSeconds * FMath::Max(0.f, Clip->RateScale);
			Time = bLooping ? FMath::Fmod(Time, Clip->GetPlayLength()) : FMath::Min(Time, Clip->GetPlayLength());
		}
	};
	Advance(Current, CurrentTime, bLoop);
	Advance(Previous, PreviousTime, true);
	Alpha = FMath::Min(1.f, Alpha + DeltaSeconds * BlendRate);
	UpperTime += DeltaSeconds;
	if (UpperTime >= UpperSeconds)
	{
		Upper = nullptr;
	}
}

FAnimInstanceProxy* UEnemyAnimInstance::CreateAnimInstanceProxy()
{
	return new FEnemyAnimProxy(this);
}
