#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SoundSubsystem.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundLibrary;
class USoundWave;
struct FBulletImpact;

/**
 * Plays the sounds in /Game/Audio/DA_Sounds by Id; without that asset the game is silent.
 * Also plays the background and everything bullets do. Sounds in the world arrive late,
 * at the speed of sound.
 */
UCLASS()
class LONESNIPER_API USoundSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** For the player's own sounds: not placed in the world. */
	void Play(FName Id, float DelaySeconds = 0.f, float Volume = 1.f);

	/** Set bFades to false for sounds that were recorded from afar. */
	void PlayAt(FName Id, const FVector& Location, bool bFades = true, float DelaySeconds = 0.f);

	/** Fades a looping sound in or out; may be called every frame. */
	void SetLoop(FName Id, bool bPlaying, float FadeSeconds = 1.f);

	/** Metres from the player's eyes. */
	double GetDistance(const FVector& Location) const;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& World) override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	USoundWave* PickTake(FName Id, float& OutVolume) const;
	void After(float Seconds, TFunction<void()> Action);
	void PlayNow(FName Id, float Volume);
	void PlayNowAt(FName Id, const FVector& Location, bool bFades);
	void PlayNowAndThen(FName Id, float MinSeconds, float MaxSeconds);

	UFUNCTION()
	void HandleImpact(const FBulletImpact& Impact);

	UFUNCTION()
	void HandlePass(const FVector& Location, double Speed);

	UPROPERTY(Transient)
	TObjectPtr<USoundLibrary> Library;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Near;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Far;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UAudioComponent>> Loops;

	TSet<FName> ActiveLoops;
	TMap<FName, double> LastImpacts; // by surface
	TWeakObjectPtr<AActor> LastShooter;
};
