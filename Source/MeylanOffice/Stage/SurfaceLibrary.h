#pragma once

#include "CoreMinimal.h"
#include "Stage/SurfaceKey.h"
#include "UObject/Object.h"

#include "SurfaceLibrary.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;

// Gives the material of each kind of surface. They come from /Game/Materials.
UCLASS()
class USurfaceLibrary : public UObject
{
	GENERATED_BODY()

public:
	// bInstanced: for the cubes of an instanced mesh, that keep their color in custom data.
	UMaterialInterface* Find(const FSurfaceKey& Key, bool bInstanced = false);

private:
	UMaterialInterface* Make(const FSurfaceKey& Key, bool bInstanced);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Made;

	TMap<FSurfaceKey, int32> Places[2];
};
