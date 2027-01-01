#include "Stage/MusicBox.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace
{
constexpr float Comes = 0.8f, Goes = 3.5f;  // seconds
constexpr float UnderVoices = 0.35f;
constexpr float Lowers = 0.25f;             // seconds
constexpr float Full = 0.7f;                // the shots and the steps of the hackers are still heard
}

FString UMusicBox::Track(MusicDirector::Mood Mood, int32 Fights)
{
	switch (Mood)
	{
	case MusicDirector::Mood::Calm: return {};
	case MusicDirector::Mood::Boss: return TEXT("boss_1");
	case MusicDirector::Mood::Ending: return TEXT("ending_1");
	case MusicDirector::Mood::Fight: break;
	}
	return FString::Printf(TEXT("fight_%d"), 1 + FMath::Max(0, Fights - 1) % FightTracks);
}

void UMusicBox::Play(MusicDirector::Mood Mood, int32 Fights, bool bTalking, float OfMusic, float Seconds)
{
	const FString Wanted = Track(Mood, Fights);
	if (!Wanted.IsEmpty() && !Playing.Contains(Wanted))
	{
		USoundWave* Sound = LoadObject<USoundWave>(nullptr, *(TEXT("/Game/Music/") + Wanted));
		if (Sound) Sound->bLooping = true;
		if (UAudioComponent* Started = Sound ? UGameplayStatics::SpawnSound2D(this, Sound, 0.0001f, 1, 0, nullptr, false, false) : nullptr)
		{
			Playing.Add(Wanted, Started);
			Loudness.Add(Wanted, 0);
		}
	}
	Lowered = FMath::Clamp(Lowered + (bTalking ? -Seconds : Seconds) / Lowers, 0.0f, 1.0f);
	for (auto It = Playing.CreateIterator(); It; ++It)
	{
		float& Loud = Loudness.FindOrAdd(It.Key());
		Loud = FMath::Clamp(Loud + (It.Key() == Wanted ? Seconds / Comes : -Seconds / Goes), 0.0f, 1.0f);
		if (!IsValid(It.Value()) || (Loud <= 0 && It.Key() != Wanted))
		{
			if (IsValid(It.Value())) It.Value()->DestroyComponent();
			Loudness.Remove(It.Key());
			It.RemoveCurrent();
			continue;
		}
		const float Volume = Full * Loud * OfMusic * OfMusic * FMath::Lerp(UnderVoices, 1.0f, Lowered);
		It.Value()->SetVolumeMultiplier(FMath::Max(Volume, 0.0001f));  // never quite zero: it would stop
	}
}

void UMusicBox::Stop()
{
	for (auto& [Name, Sound] : Playing)
		if (IsValid(Sound)) Sound->DestroyComponent();
	Playing.Empty();
	Loudness.Empty();
}
