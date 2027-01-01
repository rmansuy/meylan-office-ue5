#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;
struct ModelPlace;

// The detailed meshes for the cars, the trees and the hedges that the rules know by a name.
class FOutdoorLibrary
{
public:
	struct FPiece
	{
		UStaticMesh* Mesh = nullptr;
		FTransform Place;
		TOptional<FLinearColor> Paint;  // of the body of a car
	};

	// Number makes the things of one name different from each other. Empty for an unknown name.
	static TArray<FPiece> Pieces(const ModelPlace& Where, int32 Number);

	// The material of a slot, in this color when it is the body of a car; nothing when the slot keeps its own.
	static UMaterialInterface* Paint(const UStaticMesh& Mesh, int32 Slot, FLinearColor Color, UObject* Owner);

private:
	static TArray<FPiece> Car(const ModelPlace& Where, int32 Number);
	static TArray<FPiece> SportsCar(const ModelPlace& Where);
	static TArray<FPiece> Hedge(const ModelPlace& Where);
	static TArray<FPiece> Thing(const ModelPlace& Where, UStaticMesh* Mesh);  // as high as its room
	static TArray<FPiece> Tree(const ModelPlace& Where, UStaticMesh* Mesh, int32 Number);
	static UStaticMesh* Find(const TCHAR* Path);
};
