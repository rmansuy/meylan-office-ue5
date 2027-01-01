#pragma once

#include "CoreMinimal.h"
#include "Stage/PosedBones.h"
#include "looks/motorbike_model.h"

#include "RiderView.generated.h"

class UCharacterView;
class USurfaceLibrary;

// Someone who sits on the motorbike: bones that are not drawn, which the body and its clothes follow.
UCLASS()
class URiderView : public UPosedBones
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

	UPROPERTY(Transient)
	TObjectPtr<UCharacterView> Body;
};
