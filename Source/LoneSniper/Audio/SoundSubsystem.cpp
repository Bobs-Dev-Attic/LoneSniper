#include "Audio/SoundSubsystem.h"

#include "Audio/SoundLibrary.h"
#include "Ballistics/BallisticsSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

namespace
{
constexpr double SpeedOfSound = 343.0; // m/s
constexpr double BesidePlayer = 12.0; // metres

APawn* GetPlayerPawn(const UWorld& World)
{
	const APlayerController* Player = World.GetFirstPlayerController();
	return Player ? Player->GetPawn() : nullptr;
}
}

void USoundSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UBallisticsSubsystem* Ballistics = Collection.InitializeDependency<UBallisticsSubsystem>();
	Library = Cast<USoundLibrary>(FSoftObjectPath(TEXT("/Game/Audio/DA_Sounds.DA_Sounds")).TryLoad());
	if (!Library)
	{
		return;
	}
	Far = NewObject<USoundAttenuation>(this);
	Far->Attenuation.bAttenuate = false;
	Near = NewObject<USoundAttenuation>(this);
	Near->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	Near->Attenuation.AttenuationShapeExtents = FVector(1500.0);
	Near->Attenuation.FalloffDistance = 80000.f;
	Near->Attenuation.dBAttenuationAtMax = -40.f;
	if (Ballistics)
	{
		Ballistics->OnBulletImpact.AddDynamic(this, &USoundSubsystem::HandleImpact);
		Ballistics->OnBulletPass.AddDynamic(this, &USoundSubsystem::HandlePass);
	}
}

void USoundSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	for (const TCHAR* Id : {TEXT("amb_field_wind_loop"), TEXT("amb_birds_loop"), TEXT("amb_insects_loop")})
	{
		SetLoop(Id, true, 2.f);
	}
	PlayNowAndThen(TEXT("amb_wind_gust"), 15.f, 40.f);
	PlayNowAndThen(TEXT("amb_distant_battle"), 25.f, 70.f);
}

bool USoundSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

double USoundSubsystem::GetDistance(const FVector& Location) const
{
	const APawn* Player = GetPlayerPawn(*GetWorld());
	return Player ? FVector::Dist(Player->GetPawnViewLocation(), Location) / 100.0 : 0.0;
}

USoundWave* USoundSubsystem::PickTake(FName Id, float& OutVolume) const
{
	const FSoundTakes* Sound = Library ? Library->Sounds.Find(Id) : nullptr;
	if (!Sound || Sound->Takes.IsEmpty())
	{
		return nullptr;
	}
	OutVolume = Sound->Volume;
	return Sound->Takes[FMath::RandHelper(Sound->Takes.Num())];
}

void USoundSubsystem::After(float Seconds, TFunction<void()> Action)
{
	if (Seconds <= 0.f)
	{
		Action();
		return;
	}
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(
		Timer, FTimerDelegate::CreateWeakLambda(this, MoveTemp(Action)), Seconds, false);
}

void USoundSubsystem::Play(FName Id, float DelaySeconds, float Volume)
{
	After(DelaySeconds, [this, Id, Volume] { PlayNow(Id, Volume); });
}

void USoundSubsystem::PlayAt(FName Id, const FVector& Location, bool bFades, float DelaySeconds)
{
	After(DelaySeconds + static_cast<float>(GetDistance(Location) / SpeedOfSound),
		[this, Id, Location, bFades] { PlayNowAt(Id, Location, bFades); });
}

void USoundSubsystem::PlayNow(FName Id, float Volume)
{
	float Level = 1.f;
	if (USoundWave* Take = PickTake(Id, Level))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Sound %s"), *Take->GetName());
		UGameplayStatics::PlaySound2D(this, Take, Level * Volume, FMath::FRandRange(0.96f, 1.04f));
	}
}

void USoundSubsystem::PlayNowAt(FName Id, const FVector& Location, bool bFades)
{
	float Level = 1.f;
	if (USoundWave* Take = PickTake(Id, Level))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Sound %s at %.0f m"), *Take->GetName(), GetDistance(Location));
		UGameplayStatics::PlaySoundAtLocation(this, Take, Location, FRotator::ZeroRotator, Level,
			FMath::FRandRange(0.96f, 1.04f), 0.f, bFades ? Near : Far);
	}
}

void USoundSubsystem::PlayNowAndThen(FName Id, float MinSeconds, float MaxSeconds)
{
	After(FMath::FRandRange(MinSeconds, MaxSeconds), [this, Id, MinSeconds, MaxSeconds]
	{
		PlayNow(Id, 1.f);
		PlayNowAndThen(Id, MinSeconds, MaxSeconds);
	});
}

void USoundSubsystem::SetLoop(FName Id, bool bPlaying, float FadeSeconds)
{
	if (bPlaying == ActiveLoops.Contains(Id))
	{
		return;
	}
	float Level = 1.f;
	USoundWave* Take = PickTake(Id, Level);
	if (!Take)
	{
		return;
	}
	UE_LOG(LogTemp, Verbose, TEXT("Sound %s %s"), *Take->GetName(), bPlaying ? TEXT("starts") : TEXT("stops"));
	TObjectPtr<UAudioComponent>& Component = Loops.FindOrAdd(Id);
	if (bPlaying)
	{
		ActiveLoops.Add(Id);
		if (!Component)
		{
			Component = UGameplayStatics::CreateSound2D(this, Take, 1.f, 1.f, 0.f, nullptr, false, false);
		}
		if (Component)
		{
			Component->FadeIn(FadeSeconds, Level);
		}
	}
	else
	{
		ActiveLoops.Remove(Id);
		if (Component)
		{
			Component->FadeOut(FadeSeconds, 0.f);
		}
	}
}

void USoundSubsystem::HandleImpact(const FBulletImpact& Impact)
{
	const FString Surface = Impact.Surface.ToString();
	if (Impact.Surface.IsNone() || Impact.Surface == TEXT("flesh"))
	{
		return; // whoever was hit makes the sound
	}
	// A bullet skipping along the ground would otherwise rattle.
	double& Last = LastImpacts.FindOrAdd(Impact.Surface, -1000.0);
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - Last < 0.4 && Impact.Shooter == LastShooter)
	{
		return;
	}
	Last = Now;
	LastShooter = Impact.Shooter;
	const double Distance = GetDistance(Impact.Location);
	const bool bIncoming = Impact.Shooter.Get() != GetPlayerPawn(*GetWorld());

	if (Impact.bRicocheted && Impact.Surface != TEXT("wood") && Distance < 400.0)
	{
		PlayAt(FName(TEXT("ricochet_") + Surface), Impact.Location);
	}
	else if (bIncoming && Distance < BesidePlayer && Impact.Surface == TEXT("dirt"))
	{
		PlayAt(TEXT("bullet_near_dirt"), Impact.Location);
	}
	else if (bIncoming && Distance < BesidePlayer && Impact.Surface == TEXT("concrete"))
	{
		PlayAt(TEXT("bullet_near_wall"), Impact.Location);
	}
	else if (Impact.Surface == TEXT("dirt") && Distance > 120.0)
	{
		PlayAt(TEXT("impact_dirt_far"), Impact.Location, false);
	}
	else if (Impact.Surface == TEXT("steel") && Distance > 120.0)
	{
		PlayAt(Distance > 400.0 ? TEXT("impact_steel_far") : TEXT("impact_steel_mid"), Impact.Location, false);
	}
	else
	{
		PlayAt(FName(TEXT("impact_") + Surface), Impact.Location);
	}
}

void USoundSubsystem::HandlePass(const FVector& Location, double Speed)
{
	const double Distance = GetDistance(Location);
	if (Speed > SpeedOfSound && Distance < 15.0)
	{
		PlayAt(TEXT("bullet_crack"), Location);
	}
	if (Distance < 5.0)
	{
		PlayAt(TEXT("bullet_whizz"), Location, true, 0.03f);
	}
}
