#include "Stage/PosedBones.h"

FVector UPosedBones::Where(FName Bone) const { return const_cast<UPosedBones*>(this)->GetBoneLocationByName(Bone, EBoneSpaces::ComponentSpace); }

// GetBoneQuaternion would give the one before the last changes.
FQuat UPosedBones::Turned(FName Bone) const { return const_cast<UPosedBones*>(this)->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace).GetRotation(); }

void UPosedBones::Aim(FName Bone, FName Next, const FVector& Way)
{
	const FQuat Turn = FQuat::FindBetweenVectors(Where(Next) - Where(Bone), Way);
	SetBoneRotationByName(Bone, (Turn * Turned(Bone)).Rotator(), EBoneSpaces::ComponentSpace);
}

void UPosedBones::Reach(FName First, FName Second, FName End, const FVector& Target, const FVector& Bend)
{
	const FVector From = Where(First);
	const double Upper = FVector::Dist(From, Where(Second)), Lower = FVector::Dist(Where(Second), Where(End));
	const FVector Way = (Target - From).GetSafeNormal();
	const double Far = FMath::Clamp(FVector::Dist(From, Target), FMath::Abs(Upper - Lower) + 0.1, Upper + Lower - 0.1);
	const double Along = (Upper * Upper - Lower * Lower + Far * Far) / (2 * Far);
	const FVector Aside = (Bend - Way * FVector::DotProduct(Bend, Way)).GetSafeNormal();
	const FVector Middle = From + Way * Along + Aside * FMath::Sqrt(FMath::Max(0.0, Upper * Upper - Along * Along));
	Aim(First, Second, Middle - From);
	Aim(Second, End, From + Way * Far - Where(Second));
}
