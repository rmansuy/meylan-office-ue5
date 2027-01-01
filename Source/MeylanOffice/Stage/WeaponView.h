#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "game/arsenal.h"

#include "WeaponView.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class UPartsView;
class UPosedBones;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class WeaponModel;

// The weapon and the arms of the player, in front of the eyes: a mannequin of Unreal without its head
// and its legs, moved by the rules of the game.
UCLASS()
class UWeaponView : public USceneComponent
{
	GENERATED_BODY()

public:
	UWeaponView();

	// Shot: the number of the shot, so that two flashes never look the same.
	void Show(const WeaponModel& Now, int32 Shot);
	void Hide();

	FVector GetMuzzle() const;  // from the eyes, at the size of the drawing

private:
	void Make();
	USkeletalMeshComponent* MakeArms();
	void Take(WeaponKind Kind);
	void HoldLong(WeaponKind Kind);  // the shotgun or the machine gun, with the left shoulder out of the view
	void ShowFlash(const WeaponModel& Now, int32 Shot);
	USceneComponent* GetWeapon() const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Arms;  // with the pistol or the axe
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> LongArms;  // with the shotgun or the machine gun: arms that followed the bones once cannot move alone again
	UPROPERTY(Transient)
	TObjectPtr<UPosedBones> Bones;  // that the long arms follow
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HoldPistol;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HoldRifle;
	UPROPERTY(Transient)
	TObjectPtr<UPartsView> Pistol;
	UPROPERTY(Transient)
	TObjectPtr<UPartsView> Shotgun;
	UPROPERTY(Transient)
	TObjectPtr<UPartsView> MachineGun;
	UPROPERTY(Transient)
	TObjectPtr<UPartsView> Axe;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Flash;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Flame;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;

	WeaponKind Taken = WeaponKind::Count;  // none yet
	bool bPlaced = false;  // the long weapons, in the hands
};
