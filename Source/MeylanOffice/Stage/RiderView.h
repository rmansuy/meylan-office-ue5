#pragma once

#include "Components/PoseableMeshComponent.h"
#include "CoreMinimal.h"
#include "looks/motorbike_model.h"

#include "RiderView.generated.h"

class UCharacterView;
class USurfaceLibrary;

// Someone who sits on the motorbike: bones that are not drawn, which the body and its clothes follow.
UCLASS()
class URiderView : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	void SitPlayer(USurfaceLibrary& Surfaces);
	void SitLolo(USurfaceLibrary& Surfaces);

private:
	struct FNames
	{
		const TCHAR *Hips, *Back, *Thigh, *Calf, *Foot, *Toe, *Arm, *Forearm, *Hand;  // %s: the side
		const TCHAR *Left, *Right;
	};

	void Sit(UCharacterView& Dressed, const MotorbikeModel::Seat& Seat, const FNames& Names, float Scale);
	FVector Where(FName Bone) const;
	FQuat Turned(FName Bone) const;
	void Aim(FName Bone, FName Next, const FVector& Way);  // turns a bone, so that the next one is that way
	void Reach(FName First, FName Second, FName End, const FVector& Target, const FVector& Bend);  // Bend: where the elbow or the knee goes

	UPROPERTY(Transient)
	TObjectPtr<UCharacterView> Body;
};
