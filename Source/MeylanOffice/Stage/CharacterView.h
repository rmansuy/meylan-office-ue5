#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "game/hacker.h"
#include "game/lolo.h"

#include "CharacterView.generated.h"

class CharacterModel;
class UAnimSequence;
class UBlendSpace;
class UProceduralMeshComponent;
class USurfaceLibrary;

// The body of Lolo or of a hacker: a mannequin of Unreal, moved by the rules of the game.
UCLASS()
class UCharacterView : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UCharacterView();

	void DressHacker(USurfaceLibrary& Surfaces);
	void DressLolo(USurfaceLibrary& Surfaces);  // with the picture of the face

	void Show(const Hacker& Who, float Seconds);
	void Show(const Lolo& Who, bool bCarried, float Seconds);

private:
	void Walk(const Character& Body, float Seconds);
	void Fall();  // the physics of Unreal move the body from there
	void Play(UAnimSequence* Animation);
	void Paint(FLinearColor Color, float Roughness);
	// The head of the first game, on the neck of the mannequin.
	void WearHead(const CharacterModel& Drawn, USurfaceLibrary& Surfaces);

	UPROPERTY(Transient)
	TObjectPtr<UBlendSpace> Walking;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Punches;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Hanging;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Crouching;
	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> Playing;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Head;

	FVector LastPlace = FVector::ZeroVector;
	float Speed = 0;
	int32 LastPunches = 0;
	float Punching = 0;  // seconds before the end of the punch
};
