#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "game/blood.h"

#include "BloodView.generated.h"

class UDecalComponent;

// Shows the blood: each stain is projected on what is under it.
UCLASS()
class UBloodView : public USceneComponent
{
	GENERATED_BODY()

public:
	void Show(const Blood& Now);

	int32 Count() const { return Shown; }

private:
	void Place(UDecalComponent& Decal, const Blood::Stain& Stain) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> Decals;
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInterface> Material;

	TArray<FVector4f> Drawn;  // what each one was the last time: only the ones that change are placed again
	int32 Shown = 0;
};
