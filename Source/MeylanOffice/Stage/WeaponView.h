#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "game/arsenal.h"

#include "WeaponView.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class UPartsView;
class UPointLightComponent;
class UPoseableMeshComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class USurfaceLibrary;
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
	void Show(const WeaponModel& Now, int32 Shot, USurfaceLibrary& Surfaces);
	void Hide();

	FVector GetMuzzle() const;  // from the eyes, at the size of the drawing

private:
	void Make();
	void Take(WeaponKind Kind);
	void ShowFlash(const WeaponModel& Now, int32 Shot);
	USceneComponent* GetWeapon() const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Arms;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HoldPistol;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HoldRifle;
	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> Pistol;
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
	FVector SlideAtRest = FVector::ZeroVector;
};
