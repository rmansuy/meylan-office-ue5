#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "game/sound_director.h"

#include "SoundBox.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundWave;

// Plays the sounds the rules ask for, from /Game/Sounds: one at random among those of a name.
UCLASS()
class USoundBox : public UObject
{
	GENERATED_BODY()

public:
	void Play(const SoundCue& Cue);
	void MoveLolo(Vec3 Mouth);
	bool IsLoloTalking() const;

private:
	USoundWave* Pick(const FString& Name);
	USoundAttenuation* GetFading();

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundWave>> Loaded;
	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Fading;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoloVoice;

	TMap<FString, TArray<int32>> ByName;
};
