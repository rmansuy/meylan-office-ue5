#include "Stage/RiderView.h"

#include "Engine/SkeletalMesh.h"
#include "Stage/CharacterView.h"
#include "Stage/Units.h"

namespace
{
const FQuat Ahead(FVector::UpVector, -UE_HALF_PI);  // the bodies look to the right of their component
constexpr float LoloScale = 0.86f;
}

void URiderView::SitPlayer(USurfaceLibrary& Surfaces)
{
	UCharacterView* Dressed = NewObject<UCharacterView>(GetOwner(), NAME_None, RF_Transient);
	Dressed->SetupAttachment(this);
	Dressed->RegisterComponent();
	Dressed->DressPlayer(Surfaces);
	Sit(*Dressed, MotorbikeModel::front(), {TEXT("pelvis"), TEXT("spine_02"), TEXT("thigh_%s"), TEXT("calf_%s"), TEXT("foot_%s"), TEXT("ball_%s"),
		TEXT("upperarm_%s"), TEXT("lowerarm_%s"), TEXT("hand_%s"), TEXT("l"), TEXT("r")}, 1);
}

void URiderView::SitLolo(USurfaceLibrary& Surfaces)
{
	UCharacterView* Dressed = NewObject<UCharacterView>(GetOwner(), NAME_None, RF_Transient);
	Dressed->SetupAttachment(this);
	Dressed->RegisterComponent();
	Dressed->DressLolo(Surfaces);
	Sit(*Dressed, MotorbikeModel::back(), {TEXT("Bip01-Pelvis"), TEXT("Bip01-Spine1"), TEXT("Bip01-%s-Thigh"), TEXT("Bip01-%s-Calf"), TEXT("Bip01-%s-Foot"), TEXT("Bip01-%s-Toe0"),
		TEXT("Bip01-%s-UpperArm"), TEXT("Bip01-%s-Forearm"), TEXT("Bip01-%s-Hand"), TEXT("L"), TEXT("R")}, LoloScale);
	HideBoneByName(TEXT("Bip01-Head"), PBO_None);
}

FVector URiderView::Where(FName Bone) const { return const_cast<URiderView*>(this)->GetBoneLocationByName(Bone, EBoneSpaces::ComponentSpace); }

// GetBoneQuaternion would give the one before the last changes.
FQuat URiderView::Turned(FName Bone) const { return const_cast<URiderView*>(this)->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace).GetRotation(); }

void URiderView::Aim(FName Bone, FName Next, const FVector& Way)
{
	const FQuat Turn = FQuat::FindBetweenVectors(Where(Next) - Where(Bone), Way);
	SetBoneRotationByName(Bone, (Turn * Turned(Bone)).Rotator(), EBoneSpaces::ComponentSpace);
}

void URiderView::Reach(FName First, FName Second, FName End, const FVector& Target, const FVector& Bend)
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

void URiderView::Sit(UCharacterView& Dressed, const MotorbikeModel::Seat& Seat, const FNames& Names, float Scale)
{
	Body = &Dressed;
	SetSkinnedAssetAndUpdate(Dressed.GetSkeletalMeshAsset());
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetHiddenInGame(true);  // not what follows
	SetRelativeTransform(FTransform(Ahead, FVector::ZeroVector, FVector(Scale)));
	// From the motorbike to the bones.
	const auto Inside = [&](Vec3 At) { return Ahead.UnrotateVector(FUnits::Place(At)) / Scale; };
	const auto Way = [&](Vec3 To) { return Ahead.UnrotateVector(FUnits::Direction(To)); };

	SetBoneLocationByName(Names.Hips, Inside(Seat.hips), EBoneSpaces::ComponentSpace);
	const FQuat Lean(Way({1, 0, 0}), -Seat.lean);
	SetBoneRotationByName(Names.Back, (Lean * Turned(Names.Back)).Rotator(), EBoneSpaces::ComponentSpace);
	for (const float Side : {-1.0f, 1.0f})
	{
		const auto Bone = [&](const TCHAR* Name) { return FName(FString(Name).Replace(TEXT("%s"), Side < 0 ? Names.Left : Names.Right)); };
		const auto Aside = [&](Vec3 At) { return Inside({At.x * Side, At.y, At.z}); };
		Reach(Bone(Names.Thigh), Bone(Names.Calf), Bone(Names.Foot), Aside(Seat.foot + Vec3{0, 0.085f, 0.05f}), Way({Side * 0.25f, 0.9f, -0.5f}));
		Aim(Bone(Names.Foot), Bone(Names.Toe), Way({Side * 0.12f, -0.30f, -1}));
		Reach(Bone(Names.Arm), Bone(Names.Forearm), Bone(Names.Hand), Aside(Seat.hand), Way({Side * 0.8f, -0.9f, 0.3f}));
	}
	Dressed.SetRelativeTransform(FTransform::Identity);
	Dressed.SetLeaderPoseComponent(this, true);
	Dressed.SetHiddenInGame(false);
}
