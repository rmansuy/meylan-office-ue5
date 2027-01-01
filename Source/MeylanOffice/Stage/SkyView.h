#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "game/daylight.h"

#include "SkyView.generated.h"

class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// Moves the sun of the level, and shows the moon and the stars.
UCLASS()
class USkyView : public USceneComponent
{
	GENERATED_BODY()

public:
	void Show(const Daylight& Now);

private:
	void Make();

	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Sun;  // the one of the level
	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Stars;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Twinkling;
	float Shown = -1;  // the night the last time something moved
};
