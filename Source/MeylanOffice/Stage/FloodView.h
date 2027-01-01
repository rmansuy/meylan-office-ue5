#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "game/flood.h"

#include "FloodView.generated.h"

// Shows the water of the toilets: what runs down the bowls, and the puddles. The meshes are made
// once; the material draws the part that the water has reached.
UCLASS()
class UFloodView : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	void Show(const Flood& Water, float Elapsed);

private:
	void Build(const Flood& Water);
	void AddFalls(const Flood& Water);

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> Puddle;
	float Drawn = -1;  // how far the water was the last time
};
