#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "game/level.h"
#include "game/wreckage.h"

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
	void ShowWreckage(const Wreckage& Broken);
	void ShowNight(float Night);  // the street lamps, and the windows of the neighbours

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
	void AddBreakables();
	void DrawBreakables(FIntPoint Square);
	void FindOwners();
	void Remember(int32 What, UInstancedStaticMeshComponent* Group, int32 Number, const FTransform& Place, bool bLight);
	int32 OwnerOf(const Box& Block) const;
	void AddLand();
	void AddNightLights();
	UProceduralMeshComponent* AddMesh(bool bShadows);  // still empty
	void AddLabels();

	UPROPERTY(Transient)
	TObjectPtr<USurfaceLibrary> Surfaces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Parts;

	UPROPERTY(Transient)
	TMap<FIntPoint, TObjectPtr<UProceduralMeshComponent>> Breakables;  // by square of the office: the windows, and what is not an instance
	std::vector<Box> BrokenWindows;

	// Where a thing that breaks is among the instances.
	struct FShown
	{
		UInstancedStaticMeshComponent* Group;  // kept by Parts
		int32 Number;
		FTransform Place;
		bool bLight;  // it goes out before the rest
	};
	TArray<TArray<FShown>> Shown;  // by number in Map.fragiles
	TArray<int32> BlockOwners, DecorOwners, FurnitureOwners;  // the thing that each box is a part of, or INDEX_NONE
	std::vector<Wreckage::State> States;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> NightLights;
	bool bNight = false;
	int32 WreckageSeen = 0;

	Level Map;
	TBitArray<> Replaced;  // the corners of Map.models that a detailed mesh stands for
	bool bBuilt = false;
};
