#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "EnemyAnimInstance.generated.h"

class UAnimSequence;

/** Loops one clip at a time and crossfades between them, without an Animation Blueprint. */
UCLASS(Transient, NotBlueprintable)
class LONESNIPER_API UEnemyAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Does nothing if the clip is already playing. */
	void PlayLoop(UAnimSequence* Clip, float BlendSeconds = 0.25f);

	/** StartFraction, 0..1, keeps several enemies from moving in unison. */
	void SetStartFraction(float Fraction) { StartFraction = Fraction; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	friend struct FEnemyAnimProxy;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Current;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Previous;

	float CurrentTime = 0.f;
	float PreviousTime = 0.f;
	float Alpha = 1.f; // weight of Current
	float BlendRate = 4.f;
	float StartFraction = 0.f;
};
