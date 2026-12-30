#include "Stage/CharacterView.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Engine/SkeletalMesh.h"
#include "ProceduralMeshComponent.h"
#include "Stage/BlockMesh.h"
#include "Stage/HackerGunView.h"
#include "Stage/Units.h"
#include "looks/character_model.h"

namespace
{
const FString People = TEXT("/Game/Characters/People/");
const FName Head(TEXT("Bip01-Head")), Chest(TEXT("Bip01-Spine2"));

template <typename T>
T* Load(const FString& Name)
{
	return LoadObject<T>(nullptr, *(People + Name + TEXT(".") + FPaths::GetBaseFilename(Name)));
}

constexpr float CrouchTime = 0.15f;  // of a landing: the knees are bent

constexpr float ArmedStride = 150;    // centimetres per second, of the walk with a weapon
constexpr float Standing = 25;

// The bodies look to the right of their component.
const FQuat Ahead(FVector::UpVector, -UE_HALF_PI);
}

UCharacterView::UCharacterView()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetAnimationMode(EAnimationMode::AnimationSingleNode);
	bCastDynamicShadow = true;
}

void UCharacterView::TakeBody(const FString& Name)
{
	SetSkeletalMesh(Load<USkeletalMesh>(TEXT("SKM_") + Name));
	Walking = Load<UBlendSpace>(TEXT("Anims/BS_Idle_Walk_Run"));
	// What was not given a material is not worn: a weapon, locks of hair.
	const TArray<FSkeletalMaterial>& Slots = GetSkeletalMeshAsset()->GetMaterials();
	for (int32 I = 0; I < Slots.Num(); ++I)
		if (!Slots[I].MaterialInterface) ShowMaterialSection(I, I, false, 0);
}

void UCharacterView::DressHacker(HackerKind Kind, USurfaceLibrary& Surfaces)
{
	const TCHAR* Names[] = {TEXT("regular"), TEXT("runner"), TEXT("brute"), TEXT("boss")};
	TakeBody(Names[static_cast<int32>(Kind)]);
	Wear(CharacterModel::hacker(Kind), Surfaces);
	SetRelativeScale3D(FVector(HackerSpec::of(Kind).size));
}

void UCharacterView::Arm(WeaponKind Kind, USurfaceLibrary& Surfaces)
{
	const bool bPistol = Kind == WeaponKind::Pistol;
	Aiming = Load<UAnimSequence>(bPistol ? TEXT("Anims/MF_Pistol_Idle_ADS") : TEXT("Anims/MF_Rifle_Idle_ADS"));
	ArmedWalk = Load<UAnimSequence>(bPistol ? TEXT("Anims/MF_Pistol_Walk_Fwd") : TEXT("Anims/MF_Rifle_Walk_Fwd"));
	PlayAnimation(Aiming, true);
	Playing = Aiming;
	TickAnimation(0, false);
	RefreshBoneTransforms();
	Gun = NewObject<UHackerGunView>(GetOwner(), NAME_None, RF_Transient);
	Gun->Take(Kind, *this, Surfaces);
}

void UCharacterView::DressLolo(USurfaceLibrary& Surfaces)
{
	TakeBody(TEXT("lolo"));
	Hanging = Load<UAnimSequence>(TEXT("Anims/MM_Fall_Loop"));
	for (const TCHAR* Name : {TEXT("01"), TEXT("02")}) Punches.Add(Load<UAnimSequence>(FString(TEXT("Anims/MM_Attack_")) + Name));
	Crouching = Load<UAnimSequence>(TEXT("Anims/MM_Land"));
	Wear(CharacterModel::lolo(), Surfaces);
	HideBoneByName(Head, PBO_None);  // the one with the picture is in its place
}

void UCharacterView::Wear(const CharacterModel& Drawn, USurfaceLibrary& Surfaces)
{
	FBlockMesh OnHead, OnChest;
	if (Drawn.face()) OnHead.Add(*Drawn.face(), true);
	for (const Box& Block : Drawn.boxes()) OnHead.Add(Block);
	for (const Box& Block : Drawn.chest()) OnChest.Add(Block);
	if (Drawn.face() || !Drawn.boxes().empty()) Attach(OnHead, Head, Surfaces);
	if (!Drawn.chest().empty()) Attach(OnChest, Chest, Surfaces);
}

void UCharacterView::Attach(const FBlockMesh& Triangles, FName Bone, USurfaceLibrary& Surfaces)
{
	const FReferenceSkeleton& Bones = GetSkeletalMeshAsset()->GetRefSkeleton();
	const auto PlaceOf = [&](FName Name) {
		FTransform InBody = FTransform::Identity;
		for (int32 I = Bones.FindBoneIndex(Name); I != INDEX_NONE; I = Bones.GetParentIndex(I)) InBody *= Bones.GetRefBonePose()[I];
		return InBody;
	};
	UProceduralMeshComponent* Worn = NewObject<UProceduralMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Worn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Triangles.Show(*Worn, Surfaces);
	// The space of the drawing looks along +X, the one of the body along +Y.
	const FTransform Drawing(Ahead.Inverse());
	Worn->SetupAttachment(this, Bone);
	Worn->SetRelativeTransform(Drawing.GetRelativeTransform(PlaceOf(Bone)));
	Worn->RegisterComponent();
}

void UCharacterView::Show(const Hacker& Who, float Seconds)
{
	if (!Who.alive())
	{
		if (Gun) Gun->Show(0, false, Seconds);
		Fall();
		return;
	}
	const FTransform Place = FUnits::Transform(translation(Who.body.feet()) * rotation_y(Who.body.yaw()));
	SetWorldLocationAndRotation(Place.GetLocation(), Place.GetRotation() * Ahead);
	Walk(Who.body, Seconds);
	if (!Gun) return;
	WalkArmed(Who.shooting());
	Gun->Show(Who.flash, Who.bullets > 0, Seconds);
}

void UCharacterView::Show(const Lolo& Who, bool bCarried, float Seconds)
{
	const FTransform Place = FUnits::Transform(CharacterModel::place(Who, bCarried));
	SetWorldTransform(FTransform(Place.GetRotation() * Ahead, Place.GetLocation(), Place.GetScale3D()));
	Punching -= Seconds;
	if (Who.punch() > 0.9f && Punching < 0.3f)
	{
		Playing = nullptr;
		Punching = 0.6f;
		Play(Punches[++LastPunches % Punches.Num()]);
	}
	if (bCarried && Playing != Hanging) PlayAnimation(Hanging, true), Playing = Hanging;
	if (bCarried) return;
	if (Punching <= 0 && Who.hidden())
	{
		Play(Crouching);
		SetPosition(CrouchTime, false);
		SetPlayRate(0);
	}
	else if (Punching <= 0) Walk(Who.body(), Seconds);
}

void UCharacterView::DestroyComponent(bool bPromoteChildren)
{
	TArray<USceneComponent*> Parts;
	GetChildrenComponents(true, Parts);
	for (USceneComponent* Part : Parts) Part->DestroyComponent();
	Super::DestroyComponent(bPromoteChildren);
}

void UCharacterView::Fall()
{
	if (IsSimulatingPhysics()) return;
	SetCollisionProfileName(TEXT("Ragdoll"));
	SetSimulatePhysics(true);
	// Pushed backwards by the shot; the body looks along its Y axis.
	AddImpulse(GetRightVector() * -220, Chest, true);
}

void UCharacterView::Walk(const Character& Body, float Seconds)
{
	const FVector Place = FUnits::Place(Body.feet());
	const float Now = Seconds > 0 ? FMath::Min(FVector::Dist2D(Place, LastPlace) / Seconds, 600.0) : 0;
	LastPlace = Place;
	Speed = FMath::FInterpTo(Speed, Now, Seconds, 8);
	if (Gun) return;
	if (Playing != Walking)
	{
		Playing = Walking;
		SetPlayRate(1);
		PlayAnimation(Walking, true);
	}
	if (UAnimSingleNodeInstance* Node = GetSingleNodeInstance()) Node->SetBlendSpacePosition(FVector(0, Speed / GetComponentScale().X, 0));  // direction, then speed: long legs make fewer steps
}

void UCharacterView::WalkArmed(bool bAiming)
{
	UAnimSequence* Wanted = bAiming || Speed < Standing ? Aiming : ArmedWalk;
	if (Playing != Wanted) PlayAnimation(Wanted, true), Playing = Wanted;
	SetPlayRate(Wanted == ArmedWalk ? Speed / GetComponentScale().X / ArmedStride : 1);
}

void UCharacterView::Play(UAnimSequence* Animation)
{
	if (Playing == Animation) return;
	Playing = Animation;
	SetPlayRate(1);
	PlayAnimation(Animation, false);
}
