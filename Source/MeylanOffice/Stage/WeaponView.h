#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"

#include "WeaponView.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPoseableMeshComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class WeaponModel;

// The pistol and the arms of the player, in front of the eyes: a mannequin of Unreal without its head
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

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Arms;
	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> Pistol;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Flash;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Flame;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;

	FVector SlideAtRest = FVector::ZeroVector;
};
