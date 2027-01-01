#pragma once

#include <vector>

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "looks/mesh_part.h"

#include "GrenadeView.generated.h"

class UPartsView;
class UPointLightComponent;

// Shows the grenades, and the light when they blow up. The fire and the smoke are in the debris.
UCLASS()
class UGrenadeView : public USceneComponent
{
	GENERATED_BODY()

public:
	void Show(const std::vector<MeshPart>& Flying, const std::vector<Vec3>& Blasts, float Seconds);
	float GetLight() const { return Strength; }  // 1 when one blows up, then down to 0

private:
	void Make();

	UPROPERTY(Transient)
	TObjectPtr<UPartsView> Shells;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;
	float Strength = 0;
};
