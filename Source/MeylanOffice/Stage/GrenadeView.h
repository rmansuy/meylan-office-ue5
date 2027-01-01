#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "game/grenades.h"

#include "GrenadeView.generated.h"

class UPartsView;
class UPointLightComponent;
class USurfaceLibrary;

// Shows the grenades, and the light when they blow up. The fire and the smoke are in the debris.
UCLASS()
class UGrenadeView : public USceneComponent
{
	GENERATED_BODY()

public:
	void Show(const Grenades& Now, float Seconds, USurfaceLibrary& Surfaces);
	float GetLight() const { return Strength; }  // 1 when one blows up, then down to 0

private:
	void Make();

	UPROPERTY(Transient)
	TObjectPtr<UPartsView> Shells;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;
	float Strength = 0;
};
