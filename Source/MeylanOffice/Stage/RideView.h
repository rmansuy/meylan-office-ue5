#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "game/ride.h"

#include "RideView.generated.h"

class UPartsView;
class URiderView;
class USpotLightComponent;
class USurfaceLibrary;

// The motorbike of the end, with the player and Lolo on it.
UCLASS()
class URideView : public USceneComponent
{
	GENERATED_BODY()

public:
	void Show(const Ride& Now, USurfaceLibrary& Surfaces);

private:
	void Make(USurfaceLibrary& Surfaces);

	UPROPERTY(Transient)
	TObjectPtr<UPartsView> Motorbike;
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Seats;  // moves with it
	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> Headlight;
};
