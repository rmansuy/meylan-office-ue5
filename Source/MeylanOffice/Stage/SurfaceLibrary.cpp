#include "Stage/SurfaceLibrary.h"

#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeylanOffice.h"

namespace
{
template <typename T>
T* Load(const FString& Folder, const FString& Name)
{
	const FString Path = FString::Printf(TEXT("/Game/%s/%s.%s"), *Folder, *Name, *Name);
	T* Found = LoadObject<T>(nullptr, *Path);
	if (!Found) UE_LOG(LogMeylan, Error, TEXT("%s is missing: run tools/make_assets.sh"), *Path);
	return Found;
}
}

UMaterialInterface* USurfaceLibrary::Find(const FSurfaceKey& Key, bool bInstanced)
{
	if (const int32* Place = Places[bInstanced].Find(Key)) return Made[*Place];
	Places[bInstanced].Add(Key, Made.Num());
	Made.Add(Make(Key, bInstanced));
	return Made.Last();
}

UMaterialInterface* USurfaceLibrary::Make(const FSurfaceKey& Key, bool bInstanced)
{
	if (Key.bGlass)
	{
		UMaterialInterface* Glass = Load<UMaterialInterface>(TEXT("Materials"), TEXT("M_Glass"));
		if (!Key.bShard || !Glass) return Glass;
		UMaterialInstanceDynamic* Shard = UMaterialInstanceDynamic::Create(Glass, this);
		Shard->SetScalarParameterValue(TEXT("Thin"), 0.55f);
		Shard->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.72f, 0.90f, 0.93f));
		return Shard;
	}
	UMaterialInterface* Parent = Load<UMaterialInterface>(TEXT("Materials"), bInstanced ? TEXT("M_SurfaceInstanced") : TEXT("M_Surface"));
	if (!Parent) return nullptr;
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, this);

	if (Key.Bumps != Relief::None)
	{
		const FString Name = UTF8_TO_TCHAR(relief_name(Key.Bumps));
		Material->SetTextureParameterValue(TEXT("Relief"), Load<UTexture2D>(TEXT("Textures/surfaces"), Name));
		Material->SetScalarParameterValue(TEXT("Bumps"), 1);
	}
	Material->SetScalarParameterValue(TEXT("Grass"), Key.Bumps == Relief::Grass);
	Material->SetScalarParameterValue(TEXT("Tiles"), Key.bTiled);
	Material->SetScalarParameterValue(TEXT("Panels"), Key.bPanels);

	float Strength = 0;
	if (Key.Light == Glow::Lamp) Strength = 14;
	if (Key.Light == Glow::Led) Strength = 3;
	if (Key.Light >= Glow::Code) Strength = 1.6f;
	Material->SetScalarParameterValue(TEXT("Glow"), Strength);

	if (Key.HasPicture())
	{
		UTexture2D* Picture = Key.bFace ? Load<UTexture2D>(TEXT("Textures/characters"), TEXT("lolo"))
			: Key.Light >= Glow::Code ? Load<UTexture2D>(TEXT("Textures/screens"), UTF8_TO_TCHAR(glow_name(Key.Light)))
			: Load<UTexture2D>(TEXT("Textures/posters"), UTF8_TO_TCHAR(poster_name(Key.Picture)));
		Material->SetTextureParameterValue(TEXT("Picture"), Picture);
		Material->SetScalarParameterValue(TEXT("HasPicture"), 1);
		Material->SetScalarParameterValue(TEXT("Screen"), Key.Light >= Glow::Code);
	}
	return Material;
}
