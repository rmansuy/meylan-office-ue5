#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "game/sound_director.h"
#include "game/voice_lines.h"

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
	void LoadWords(const FString& File);
	void Play(const SoundCue& Cue);
	void SetVolumes(float OfVoices, float OfNoises);  // from 0 to 1, for the sounds to come
	void StopVoices();
	void MoveLolo(Vec3 Mouth);
	void MoveBoss(std::optional<Vec3> Mouth);  // none: they do not talk any more
	bool IsTalking() const;  // Lolo, the player or the boss
	FString GetWords() const;  // what is being said, and by whom; empty when nobody talks

private:
	USoundWave* Pick(const FString& Name, int32& Number);
	USoundAttenuation* GetFading(bool bVoice);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundWave>> Loaded;
	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Fadings[2];  // of the noises, of the voices
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoloVoice;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HeroVoice;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BossVoice;

	TMap<FString, TArray<int32>> ByName;
	VoiceLines Lines;
	float VoiceVolume = 1, NoiseVolume = 1;
	FString LoloWords, HeroWords, BossWords;
};
