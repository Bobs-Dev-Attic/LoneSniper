#include "Enemy/EnemyAnimInstance.h"

#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"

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
	}

	virtual bool Evaluate(FPoseContext& Output) override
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

private:
	static void Sample(const UAnimSequence& Clip, float Time, FPoseContext& Pose)
	{
		FAnimationPoseData Data(Pose);
		Clip.GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Time), false, FDeltaTimeRecord(), true));
	}

	const UAnimSequence* Current = nullptr;
	const UAnimSequence* Previous = nullptr;
	float CurrentTime = 0.f;
	float PreviousTime = 0.f;
	float Alpha = 1.f;
};

void UEnemyAnimInstance::PlayLoop(UAnimSequence* Clip, float BlendSeconds)
{
	if (!Clip || Clip == Current)
	{
		return;
	}
	Previous = Current;
	PreviousTime = CurrentTime;
	Current = Clip;
	CurrentTime = StartFraction * Clip->GetPlayLength();
	Alpha = Previous ? 0.f : 1.f;
	BlendRate = 1.f / FMath::Max(BlendSeconds, 0.01f);
}

void UEnemyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	auto Advance = [DeltaSeconds](const UAnimSequence* Clip, float& Time)
	{
		if (Clip && Clip->GetPlayLength() > 0.f)
		{
			Time = FMath::Fmod(Time + DeltaSeconds, Clip->GetPlayLength());
		}
	};
	Advance(Current, CurrentTime);
	Advance(Previous, PreviousTime);
	Alpha = FMath::Min(1.f, Alpha + DeltaSeconds * BlendRate);
}

FAnimInstanceProxy* UEnemyAnimInstance::CreateAnimInstanceProxy()
{
	return new FEnemyAnimProxy(this);
}
