#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
struct ModelPlace;

// The detailed meshes of /Game/Furniture, for the furniture that the rules know by a name.
class FFurnitureLibrary
{
public:
	struct FPiece
	{
		UStaticMesh* Mesh = nullptr;
		FTransform Place;
	};

	// What to show there; nothing when there is no such mesh: the simple model stays. Number makes
	// the plants different from each other.
	static TArray<FPiece> Pieces(const ModelPlace& Where, int32 Number);
};
