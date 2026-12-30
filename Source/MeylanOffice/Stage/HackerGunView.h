#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "game/arsenal.h"

#include "HackerGunView.generated.h"

class UMaterialInstanceDynamic;
class UPartsView;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class USurfaceLibrary;

// The weapon in the right hand of a hacker, and its flash. It looks along its X axis, from the top of its grip.
UCLASS()
class UHackerGunView : public USceneComponent
{
	GENERATED_BODY()

public:
	void Take(WeaponKind Kind, USkeletalMeshComponent& Body, USurfaceLibrary& Surfaces);
	void Show(float Flash, bool bShooting, float Seconds);  // Flash: 1 just after a shot, then down to 0

	// Where the grip is in the space of the hand, for a body that aims: the weapon looks straight ahead.
	static FTransform InHand(const USkeletalMeshComponent& Body);

private:
	FVector GetMuzzle() const;  // from the grip

	UPROPERTY(Transient)
	TObjectPtr<UPartsView> Blocks;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Fire;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Flame;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(Transient)
	TObjectPtr<USurfaceLibrary> Library;

	WeaponKind Taken = WeaponKind::Pistol;
	float Turned = 0;  // the barrels of the machine gun
	int32 Shots = 0;
	float LastFlash = 0;
};
