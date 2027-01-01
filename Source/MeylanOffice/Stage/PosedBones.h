#pragma once

#include "Components/PoseableMeshComponent.h"
#include "CoreMinimal.h"

#include "PosedBones.generated.h"

// Bones that the code puts where they must be. All in the space of the component.
UCLASS()
class UPosedBones : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	FVector Where(FName Bone) const;
	FQuat Turned(FName Bone) const;
	void Aim(FName Bone, FName Next, const FVector& Way);  // turns a bone, so that the next one is that way
	void Reach(FName First, FName Second, FName End, const FVector& Target, const FVector& Bend);  // Bend: where the elbow or the knee goes
};
