#include "Stage/SoundBox.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/ReverbEffect.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "Stage/Units.h"
#include "game/game.h"

namespace
{
constexpr float Clear = 20000, BehindWalls = 300, VoiceBehindWalls = 2600;  // Hz: what is higher is not heard
constexpr float LostInWalls = 0.5f;  // of the volume of the noises
constexpr float Variation = 0.05f;  // how much higher or lower the same noise may be
const FName EchoNames[] = {TEXT("Outside"), TEXT("Room"), TEXT("Hall")};
}

void USoundBox::LoadWords(const FString& File) { Lines = VoiceLines::load(TCHAR_TO_UTF8(*File)); }

void USoundBox::Listen(const Game& Now)
{
	if (Walls.empty()) Walls = Now.level().boxes;
	Ears = Now.camera().position;
	const Acoustics::Place Place = Acoustics::around(Walls, Ears);
	if (Around && *Around == Place) return;
	if (Around) UGameplayStatics::DeactivateReverbEffect(this, EchoNames[static_cast<int32>(*Around)]);
	UGameplayStatics::ActivateReverbEffect(this, GetEcho(Place), EchoNames[static_cast<int32>(Place)], 1, 1, 0.4f);
	Around = Place;
}

void USoundBox::Play(const SoundCue& Cue)
{
	int32 Number = 0;
	USoundWave* Sound = Pick(UTF8_TO_TCHAR(Cue.name.c_str()), Number);
	if (!Sound) return;
	if (Cue.voice()) (Cue.hero ? HeroWords : Cue.boss ? BossWords : LoloWords) = UTF8_TO_TCHAR(Lines.text(Cue.name, Number).c_str());
	const float Volume = Cue.volume * (Cue.voice() ? VoiceVolume : NoiseVolume);
	if (Cue.hero) HeroVoice = UGameplayStatics::SpawnSound2D(this, Sound, Volume);
	else if (Cue.signal()) UGameplayStatics::PlaySound2D(this, Sound, Volume);
	if (Cue.hero || Cue.signal()) return;

	if (Cue.lolo && LoloVoice) LoloVoice->Stop();
	const float Pitch = Cue.voice() ? 1 : FMath::FRandRange(1 - Variation, 1 + Variation);
	const Vec3 From = Cue.place.value_or(Ears);
	UAudioComponent* Heard = UGameplayStatics::SpawnSoundAtLocation(this, Sound, FUnits::Place(From), FRotator::ZeroRotator, Volume, Pitch, 0,
		GetFading(Cue.voice() ? EKind::Voice : Cue.place ? EKind::Noise : EKind::Own));
	if (Heard && Cue.place) Muffle(*Heard, From, Cue.voice());
	if (Cue.lolo) LoloVoice = Heard;
	if (Cue.boss) BossVoice = Heard;
}

void USoundBox::Muffle(UAudioComponent& Sound, Vec3 From, bool bVoice) const
{
	const float Stopped = Acoustics::muffled(Walls, From, Ears);
	if (!bVoice) Sound.SetVolumeMultiplier(Sound.VolumeMultiplier * (1 - LostInWalls * Stopped));  // once: noises do not move
	Sound.SetLowPassFilterEnabled(Stopped > 0);
	// As the ear counts: the same step from 200 to 400 Hz as from 2000 to 4000.
	Sound.SetLowPassFilterFrequency(Clear * FMath::Pow((bVoice ? VoiceBehindWalls : BehindWalls) / Clear, Stopped));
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
	if (!IsValid(LoloVoice) || !LoloVoice->IsPlaying()) return;
	LoloVoice->SetWorldLocation(FUnits::Place(Mouth));
	Muffle(*LoloVoice, Mouth, true);
}

void USoundBox::MoveBoss(std::optional<Vec3> Mouth)
{
	if (!IsValid(BossVoice) || !BossVoice->IsPlaying()) return;
	if (!Mouth) return BossVoice->Stop();
	BossVoice->SetWorldLocation(FUnits::Place(*Mouth));
	Muffle(*BossVoice, *Mouth, true);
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
	// Any of them but the last one: nobody says the same thing twice in a row.
	const int32* Before = Last.Find(Name);
	int32 Chosen = FMath::RandHelper(Before && Numbers->Num() > 1 ? Numbers->Num() - 1 : Numbers->Num());
	if (Before && Numbers->Num() > 1 && Chosen >= *Before) ++Chosen;
	Last.Add(Name, Chosen);
	Number = Chosen + 1;
	return Loaded[(*Numbers)[Chosen]].Get();
}

USoundAttenuation* USoundBox::GetFading(EKind Kind)
{
	TObjectPtr<USoundAttenuation>& Fading = Fadings[static_cast<int32>(Kind)];
	if (!Fading)
	{
		const bool bVoice = Kind == EKind::Voice;
		Fading = NewObject<USoundAttenuation>(this);
		FSoundAttenuationSettings& Settings = Fading->Attenuation;
		Settings.AttenuationShapeExtents = FVector(bVoice ? 600 : 200, 0, 0);
		Settings.FalloffDistance = bVoice ? 12000 : 6000;
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		if (bVoice) Settings.dBAttenuationAtMax = -9;  // Lolo is understood from the other end of the building
		if (Kind == EKind::Own) Settings.bAttenuate = Settings.bSpatialize = false;
		Settings.bEnableReverbSend = true;
		Settings.ReverbSendMethod = EReverbSendMethod::Manual;
		Settings.ManualReverbSendLevel = bVoice ? 0.12f : 0.35f;  // less for the voices: they must be understood
	}
	return Fading;
}

UReverbEffect* USoundBox::GetEcho(Acoustics::Place Place)
{
	TObjectPtr<UReverbEffect>& Echo = Echoes[static_cast<int32>(Place)];
	if (!Echo)
	{
		// Outside, only the buildings and the mountains answer, late and dull.
		const bool bOutside = Place == Acoustics::Place::Outside, bHall = Place == Acoustics::Place::Hall;
		Echo = NewObject<UReverbEffect>(this);
		Echo->DecayTime = bOutside ? 1.8f : bHall ? 2.2f : 0.7f;
		Echo->LateDelay = bOutside ? 0.1f : bHall ? 0.03f : 0.008f;
		Echo->ReflectionsDelay = bOutside ? 0.12f : bHall ? 0.02f : 0.005f;
		Echo->DecayHFRatio = bOutside ? 0.3f : bHall ? 0.7f : 0.6f;
		Echo->GainHF = bOutside ? 0.3f : 0.8f;
		Echo->Gain = bOutside ? 0.2f : bHall ? 0.7f : 0.5f;
	}
	return Echo;
}
