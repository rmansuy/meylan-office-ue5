#include "Stage/SoundBox.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "Stage/Units.h"

void USoundBox::LoadWords(const FString& File) { Lines = VoiceLines::load(TCHAR_TO_UTF8(*File)); }

void USoundBox::Play(const SoundCue& Cue)
{
	int32 Number = 0;
	USoundWave* Sound = Pick(UTF8_TO_TCHAR(Cue.name.c_str()), Number);
	if (!Sound) return;
	if (Cue.voice()) (Cue.hero ? HeroWords : Cue.boss ? BossWords : LoloWords) = UTF8_TO_TCHAR(Lines.text(Cue.name, Number).c_str());
	const float Volume = Cue.volume * (Cue.voice() ? VoiceVolume : NoiseVolume);
	if (!Cue.place)
	{
		if (Cue.hero) HeroVoice = UGameplayStatics::SpawnSound2D(this, Sound, Volume);
		else UGameplayStatics::PlaySound2D(this, Sound, Volume);
		return;
	}
	if (Cue.lolo && LoloVoice) LoloVoice->Stop();
	UAudioComponent* Voice = UGameplayStatics::SpawnSoundAtLocation(this, Sound, FUnits::Place(*Cue.place), FRotator::ZeroRotator, Volume, 1, 0, GetFading(Cue.voice()));
	if (Cue.lolo) LoloVoice = Voice;
	if (Cue.boss) BossVoice = Voice;
}

void USoundBox::SetVolumes(float OfVoices, float OfNoises)
{
	VoiceVolume = OfVoices;
	NoiseVolume = OfNoises;
}

void USoundBox::StopVoices()
{
	for (UAudioComponent* Voice : {LoloVoice.Get(), HeroVoice.Get(), BossVoice.Get()})
		if (IsValid(Voice)) Voice->Stop();
}

void USoundBox::MoveLolo(Vec3 Mouth)
{
	if (IsValid(LoloVoice) && LoloVoice->IsPlaying()) LoloVoice->SetWorldLocation(FUnits::Place(Mouth));
}

void USoundBox::MoveBoss(std::optional<Vec3> Mouth)
{
	if (!IsValid(BossVoice) || !BossVoice->IsPlaying()) return;
	if (Mouth) BossVoice->SetWorldLocation(FUnits::Place(*Mouth));
	else BossVoice->Stop();
}

bool USoundBox::IsTalking() const
{
	return (IsValid(LoloVoice) && LoloVoice->IsPlaying()) || (IsValid(HeroVoice) && HeroVoice->IsPlaying()) || (IsValid(BossVoice) && BossVoice->IsPlaying());
}

FString USoundBox::GetWords() const
{
	if (IsValid(HeroVoice) && HeroVoice->IsPlaying() && !HeroWords.IsEmpty()) return TEXT("YOU: ") + HeroWords;
	if (IsValid(BossVoice) && BossVoice->IsPlaying() && !BossWords.IsEmpty()) return TEXT("THE ROOT: ") + BossWords;
	if (IsValid(LoloVoice) && LoloVoice->IsPlaying() && !LoloWords.IsEmpty()) return TEXT("LOLO: ") + LoloWords;
	return FString();
}

USoundWave* USoundBox::Pick(const FString& Name, int32& Number)
{
	TArray<int32>* Numbers = ByName.Find(Name);
	if (!Numbers)
	{
		Numbers = &ByName.Add(Name);
		for (int32 I = 1; ; ++I)
		{
			const FString Path = FString::Printf(TEXT("/Game/Sounds/%s_%d"), *Name, I);
			USoundWave* Sound = FPackageName::DoesPackageExist(Path) ? LoadObject<USoundWave>(nullptr, *Path) : nullptr;
			if (!Sound) break;
			Numbers->Add(Loaded.Add(Sound));
		}
	}
	if (Numbers->IsEmpty()) return nullptr;
	const int32 Chosen = FMath::RandHelper(Numbers->Num());
	Number = Chosen + 1;
	return Loaded[(*Numbers)[Chosen]].Get();
}

USoundAttenuation* USoundBox::GetFading(bool bVoice)
{
	TObjectPtr<USoundAttenuation>& Fading = Fadings[bVoice];
	if (!Fading)
	{
		Fading = NewObject<USoundAttenuation>(this);
		FSoundAttenuationSettings& Settings = Fading->Attenuation;
		Settings.AttenuationShapeExtents = FVector(bVoice ? 600 : 200, 0, 0);
		Settings.FalloffDistance = bVoice ? 12000 : 6000;
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		if (bVoice) Settings.dBAttenuationAtMax = -9;  // Lolo is understood from the other end of the building
	}
	return Fading;
}
