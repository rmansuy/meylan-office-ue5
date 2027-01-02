#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "game/hacker.h"
#include "game/lolo.h"
#include "game/player.h"

#include "CharacterView.generated.h"

class CharacterModel;
class UAnimSequence;
class UBlendSpace;
class UPartsView;
class UProceduralMeshComponent;
class UHackerGunView;
class USurfaceLibrary;

// The body of Lolo or of a hacker, moved by the rules of the game with the animations of Unreal.
UCLASS()
class UCharacterView : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UCharacterView();

	void DressHacker(HackerKind Kind, USurfaceLibrary& Surfaces);
	void Arm(WeaponKind Kind);  // after DressHacker
	void HideGun(bool bHidden);
	void DressTeammate(USurfaceLibrary& Surfaces, bool bRescuer = false);  // another player; Roro is in orange
	void DressPlayer(USurfaceLibrary& Surfaces, bool bRescuer = false);  // seen from outside: a helmet on the body of the arms
	static void PaintPlayer(USkeletalMeshComponent& Player, bool bRescuer = false);  // the dark clothes of the player, or orange ones
	void DressLolo(USurfaceLibrary& Surfaces);  // with the picture of the face

	void Show(const Hacker& Who, float Seconds);
	void Show(const Player& Who, float Seconds);  // after DressTeammate, DressHacker or DressLolo
	virtual void DestroyComponent(bool bPromoteChildren = false) override;  // with what they wear and hold
	void Show(const Lolo& Who, bool bCarried, float Seconds);

private:
	void Walk(Vec3 Feet, float Seconds);
	void WalkArmed(bool bAiming);  // or stands, the weapon in front of them
	void Crouch();
	void Behead();
	void TakeAxe();  // hidden until Lolo has it
	void Fall();  // the physics of Unreal move the body from there
	void Play(UAnimSequence* Animation);
	UAnimSequence* Anim(const TCHAR* Folder, const TCHAR* Name) const;  // for this body
	void PutDownWeapon();
	void TakeBody(const FString& Name);
	// What is worn on the head and on the chest.
	void Wear(const CharacterModel& Drawn, USurfaceLibrary& Surfaces);
	UProceduralMeshComponent* Attach(const class FBlockMesh& Triangles, FName Bone, USurfaceLibrary& Surfaces);

	UPROPERTY(Transient)
	TObjectPtr<UBlendSpace> Walking;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Punches;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Hanging;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Crouching;
	UPROPERTY(Transient)
	TObjectPtr<UHackerGunView> Gun;  // none for most of them
	UPROPERTY(Transient)
	TObjectPtr<UPartsView> Axe;  // only Lolo
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Stump;  // only once the head is off
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Aiming;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ArmedWalk;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ArmedRun;
	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> Playing;

	UPROPERTY(Transient)
	TObjectPtr<USurfaceLibrary> Library;

	FVector LastPlace = FVector::ZeroVector;
	float Speed = 0;
	float WalkStride = 1, RunStride = 1;  // of the ones with a weapon
	bool bMannequin = false;  // the body of a player, with its own bones
	WeaponKind Held = WeaponKind::Count;  // none yet
	int32 LastShots = 0;
	float Flash = 0;  // 1 just after a shot of a player, then down to 0
	int32 LastPunches = 0;
	float Punching = 0;  // seconds before the end of the punch
};
