#pragma once

#include <vector>

#include "CoreMinimal.h"
#include "Stage/SurfaceKey.h"
#include "game/level.h"
#include "looks/head_model.h"

class UProceduralMeshComponent;
class USurfaceLibrary;

// Turns the blocks of the rules into triangles for Unreal, with one section for each material.
class FBlockMesh
{
public:
	void Add(const Box& Block);
	void Add(const std::vector<ModelVertex>& Triangles);
	void AddHead(const std::vector<HeadModel::Corner>& Triangles);  // with the picture of the face
	void AddShards(const std::vector<ModelVertex>& Triangles);  // of broken glass
	void Show(UProceduralMeshComponent& Component, USurfaceLibrary& Surfaces) const;  // replaces what it showed

	// The axis of the grain of the wood, in the space of the rules: the longest one of the block.
	static int32 Grain(const Box& Block);

private:
	struct FSection;
	static void Add(FSection& Section, const ModelVertex& Corner);

	struct FSection
	{
		TArray<FVector> Places, Normals;
		TArray<FVector2D> Pictures, Looks, Grains;  // Looks: roughness and metal
		TArray<FColor> Colors;
	};
	TMap<FSurfaceKey, FSection> Sections;
};
