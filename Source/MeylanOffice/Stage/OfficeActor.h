#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "game/level.h"

#include "OfficeActor.generated.h"

class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class USurfaceLibrary;

// The office, its furniture and the land around, built from a TrenchBroom map. It is built again
// each time the level is opened, so a change in the map only needs to open the level again.
UCLASS()
class AOfficeActor : public AActor
{
	GENERATED_BODY()

public:
	AOfficeActor();

	virtual void PostRegisterAllComponents() override;

	const Level& GetLevel() const { return Map; }
	USurfaceLibrary& GetSurfaces() const { return *Surfaces; }
	void ShowWindows(const std::vector<Box>& Broken);  // the others are whole

	// In the Content folder of the project.
	UPROPERTY(EditAnywhere, Category = "Office")
	FString MapFile = TEXT("Data/meylan.map");

private:
	void Build();
	void AddCubes();
	void AddFurniture();
	void AddOutdoors();
	void AddFurnitureWalls();
	UInstancedStaticMeshComponent* AddGroup(class UStaticMesh* Mesh, bool bStops);
	void AddShapes();
	void AddWindows();
	void DrawWindows(FIntPoint Square, const std::vector<Box>& Broken);
	void AddLand();
	UProceduralMeshComponent* AddMesh(bool bShadows);  // still empty
	void AddLabels();

	UPROPERTY(Transient)
	TObjectPtr<USurfaceLibrary> Surfaces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Parts;

	UPROPERTY(Transient)
	TMap<FIntPoint, TObjectPtr<UProceduralMeshComponent>> Windows;  // by square of the office
	std::vector<Box> BrokenWindows;

	Level Map;
	TBitArray<> Replaced;  // the corners of Map.models that a detailed mesh stands for
	bool bBuilt = false;
};
