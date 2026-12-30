#pragma once

#include <vector>

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "core/mat4.h"
#include "game/box.h"
#include "game/level.h"

#include "PartsView.generated.h"

class UProceduralMeshComponent;
class USurfaceLibrary;

// Shows something made of a few parts that move on their own: a truck, a helicopter, a parachute.
// A part is only made again when its blocks change, or when it has another list of triangles.
UCLASS()
class UPartsView : public USceneComponent
{
	GENERATED_BODY()

public:
	template <typename PartType>
	void Show(const std::vector<PartType>& Parts, USurfaceLibrary& Surfaces)
	{
		int32 Number = 0;
		for (const PartType& Part : Parts) 
		{
			const std::vector<ModelVertex>* Triangles = nullptr;
			if constexpr (requires { Part.triangles; }) Triangles = Part.triangles.get();
			ShowPart(Number++, Part.placement, Part.boxes, Triangles, Surfaces);
		}
		HideFrom(Number);
	}

	bool bShadows = true;

private:
	void ShowPart(int32 Number, const Mat4& Placement, const std::vector<Box>& Blocks, const std::vector<ModelVertex>* Triangles, USurfaceLibrary& Surfaces);
	void HideFrom(int32 Number);
	static uint32 Fingerprint(const std::vector<Box>& Blocks);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> Meshes;

	TArray<uint32> Fingerprints;
	TArray<const void*> Lists;  // of triangles, the last ones shown
};
