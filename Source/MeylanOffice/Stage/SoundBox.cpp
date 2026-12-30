#include "Stage/SoundBox.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "Stage/Units.h"

void USoundBox::Play(const SoundCue& Cue)
{
	USoundWave* Sound = Pick(UTF8_TO_TCHAR(Cue.name.c_str()));
	if (!Sound) return;
	if (!Cue.place)
	{
		UGameplayStatics::PlaySound2D(this, Sound, Cue.volume);
		return;
	}
	if (Cue.lolo && LoloVoice) LoloVoice->Stop();
	UAudioComponent* Voice = UGameplayStatics::SpawnSoundAtLocation(this, Sound, FUnits::Place(*Cue.place), FRotator::ZeroRotator, Cue.volume, 1, 0, GetFading());
	if (Cue.lolo) LoloVoice = Voice;
}

void USoundBox::MoveLolo(Vec3 Mouth)
{
	if (IsLoloTalking()) LoloVoice->SetWorldLocation(FUnits::Place(Mouth));
}

bool USoundBox::IsLoloTalking() const { return IsValid(LoloVoice) && LoloVoice->IsPlaying(); }

USoundWave* USoundBox::Pick(const FString& Name)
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
	return Numbers->IsEmpty() ? nullptr : Loaded[(*Numbers)[FMath::RandHelper(Numbers->Num())]].Get();
}

USoundAttenuation* USoundBox::GetFading()
{
	if (!Fading)
	{
		Fading = NewObject<USoundAttenuation>(this);
		Fading->Attenuation.AttenuationShapeExtents = FVector(200, 0, 0);
		Fading->Attenuation.FalloffDistance = 6000;
		Fading->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	}
	return Fading;
}
