#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "game/music_director.h"

#include "MusicBox.generated.h"

class UAudioComponent;

// Plays the music of the fights, from /Game/Music. It comes, goes, and gets lower when somebody talks.
UCLASS()
class UMusicBox : public UObject
{
	GENERATED_BODY()

public:
	// fights: the music is another one each time. OfMusic: from 0 to 1, as chosen in the menu.
	void Play(MusicDirector::Mood Mood, int32 Fights, bool bTalking, float OfMusic, float Seconds);
	void Stop();  // at once

	static FString Track(MusicDirector::Mood Mood, int32 Fights);  // empty when it is calm
	static constexpr int32 FightTracks = 2;

private:
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UAudioComponent>> Playing;  // by track: the last one goes as the next comes

	TMap<FString, float> Loudness;  // of each one, from 0 to 1
	float Lowered = 1;              // for the voices
};
