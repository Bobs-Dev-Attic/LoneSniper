#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SoundLibrary.generated.h"

class USoundWave;

USTRUCT(BlueprintType)
struct FSoundTakes
{
	GENERATED_BODY()

	/** One is picked at random each time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TArray<TObjectPtr<USoundWave>> Takes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (ClampMin = "0", ClampMax = "4"))
	float Volume = 1.f;
};

/** Every sound of the game by the Id in Audio/takes.csv. Made by Content/Python/setup_sounds.py. */
UCLASS(BlueprintType)
class LONESNIPER_API USoundLibrary : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TMap<FName, FSoundTakes> Sounds;
};
