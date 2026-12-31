#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "game/acoustics.h"
#include "game/sound_director.h"
#include "game/voice_lines.h"

#include "SoundBox.generated.h"

class Game;
class UAudioComponent;
class UReverbEffect;
class USoundAttenuation;
class USoundWave;

// Plays the sounds the rules ask for, from /Game/Sounds: one at random among those of a name.
UCLASS()
class USoundBox : public UObject
{
	GENERATED_BODY()

public:
	void LoadWords(const FString& File);
	void Listen(const Game& Now);  // where the ears are, before the sounds to come: the echo and the walls
	void Play(const SoundCue& Cue);
	void SetVolumes(float OfVoices, float OfNoises);  // from 0 to 1, for the sounds to come
	void StopVoices();
	void MoveLolo(Vec3 Mouth);
	void MoveBoss(std::optional<Vec3> Mouth);  // none: they do not talk any more
	bool IsTalking() const;  // Lolo, the player or the boss
	FString GetWords() const;  // what is being said, and by whom; empty when nobody talks

private:
	USoundWave* Pick(const FString& Name, int32& Number);
	enum class EKind : uint8 { Noise, Voice, Own };  // Own: made by the player
	USoundAttenuation* GetFading(EKind Kind);
	UReverbEffect* GetEcho(Acoustics::Place Place);
	void Muffle(UAudioComponent& Sound, Vec3 From, bool bVoice) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundWave>> Loaded;
	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Fadings[3];  // of each EKind
	UPROPERTY(Transient)
	TObjectPtr<UReverbEffect> Echoes[3];  // of each Acoustics::Place
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoloVoice;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HeroVoice;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BossVoice;

	TMap<FString, TArray<int32>> ByName;
	TMap<FString, int32> Last;  // the one of each name that was heard last
	std::vector<Box> Walls;
	Vec3 Ears;
	TOptional<Acoustics::Place> Around;
	VoiceLines Lines;
	float VoiceVolume = 1, NoiseVolume = 1;
	FString LoloWords, HeroWords, BossWords;
};
