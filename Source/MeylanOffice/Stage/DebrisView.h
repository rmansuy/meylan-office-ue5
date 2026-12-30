#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "game/debris.h"

#include "DebrisView.generated.h"

class UInstancedStaticMeshComponent;
class USurfaceLibrary;

// Shows what flies when somebody shoots, and the marks of the bullets.
UCLASS()
class UDebrisView : public USceneComponent
{
	GENERATED_BODY()

public:
	// Eyes: the smoke is flat, and turned towards them.
	void Show(const Debris& Flying, const std::vector<Hit>& Marks, Vec3 Eyes, USurfaceLibrary& Surfaces);

	int32 Count(Debris::Look Look) const;  // shown now
	int32 CountMarks() const;

private:
	struct FGroup
	{
		TArray<FTransform> Places;
		TArray<float> Data;  // six numbers for each: the color, then what the material needs
	};
	void Make(USurfaceLibrary& Surfaces);
	UInstancedStaticMeshComponent* AddKind(const TCHAR* Mesh, class UMaterialInterface* Material);
	static void Fill(UInstancedStaticMeshComponent& Kind, const FGroup& Group);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Kinds;  // by Debris::Look
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MarkMeshes;

	int32 MarksShown = 0;
	FVector LastMark = FVector::ZeroVector;
};
