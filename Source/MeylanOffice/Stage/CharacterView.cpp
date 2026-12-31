#include "Stage/CharacterView.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Engine/SkeletalMesh.h"
#include "ProceduralMeshComponent.h"
#include "Stage/BlockMesh.h"
#include "Stage/HackerGunView.h"
#include "Stage/PartsView.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"
#include "looks/axe_model.h"
#include "looks/character_model.h"

namespace
{
const FString People = TEXT("/Game/Characters/People/");
const FName Head(TEXT("Bip01-Head")), Chest(TEXT("Bip01-Spine2")), Neck(TEXT("Bip01-Neck")), RightHand(TEXT("Bip01-R-Hand"));

template <typename T>
T* Load(const FString& Name)
{
	return LoadObject<T>(nullptr, *(People + Name + TEXT(".") + FPaths::GetBaseFilename(Name)));
}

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
	Crouching = Load<UAnimSequence>(TEXT("Anims/MM_Unarmed_Crouch_Idle"));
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
	Library = &Surfaces;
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
	Wear(CharacterModel::lolo(), Surfaces);
	HideBoneByName(Head, PBO_None);  // the one with the picture is in its place
	TakeAxe(Surfaces);
	SetReceivesDecals(false);  // no blood on Lolo
	TArray<USceneComponent*> Parts;
	GetChildrenComponents(true, Parts);
	for (USceneComponent* Part : Parts)
		if (UPrimitiveComponent* Solid = Cast<UPrimitiveComponent>(Part)) Solid->SetReceivesDecals(false);
}

void UCharacterView::TakeAxe(USurfaceLibrary& Surfaces)
{
	// The hand is measured while it holds a pistol: the handle goes through it as the grip does.
	PlayAnimation(Load<UAnimSequence>(TEXT("Anims/MF_Pistol_Idle_ADS")), true);
	Playing = nullptr;
	TickAnimation(0, false);
	RefreshBoneTransforms();
	Axe = NewObject<UPartsView>(GetOwner(), NAME_None, RF_Transient);
	Axe->SetupAttachment(this, RightHand);
	Axe->SetRelativeTransform(UHackerGunView::InHand(*this));
	Axe->RegisterComponent();
	Axe->Show(AxeModel(AxeModel::Owner::Lolo).parts(), Surfaces);
	Axe->SetHiddenInGame(true, true);
}

void UCharacterView::Behead()
{
	if (Stump) return;
	HideBoneByName(Head, PBO_None);
	for (USceneComponent* Worn : TArray<USceneComponent*>(GetAttachChildren()))
		if (Worn->GetAttachSocketName() == Head) Worn->SetVisibility(false, true);
	const FReferenceSkeleton& Bones = GetSkeletalMeshAsset()->GetRefSkeleton();
	FTransform Place = FTransform::Identity;
	for (int32 I = Bones.FindBoneIndex(Head); I != INDEX_NONE; I = Bones.GetParentIndex(I)) Place *= Bones.GetRefBonePose()[I];
	// Where the head was: flesh around a bone. The drawing looks along +X, the body along +Y.
	const FVector At = Place.GetLocation();
	const Vec3 Middle{static_cast<float>(-At.X / 100), static_cast<float>(At.Z / 100), static_cast<float>(-At.Y / 100)};
	const auto Lump = [&](Vec3 From, Vec3 Size, Vec3 Color) {
		Box Block{Middle + From - Size * 0.5f, Middle + From + Size * 0.5f, Color};
		Block.surface = {0.2f, 0};
		return Block.rounded(FMath::Min3(Size.x, Size.y, Size.z) * 0.45f);
	};
	FBlockMesh Flesh;
	Flesh.Add(Lump({0, -0.005f, 0}, {0.105f, 0.055f, 0.105f}, {0.26f, 0.006f, 0.008f}));
	Flesh.Add(Lump({0.022f, 0.018f, 0.012f}, {0.05f, 0.04f, 0.05f}, {0.36f, 0.02f, 0.02f}));
	Flesh.Add(Lump({-0.026f, 0.014f, -0.016f}, {0.045f, 0.035f, 0.04f}, {0.18f, 0.003f, 0.004f}));
	Flesh.Add(Lump({0, 0.028f, 0.018f}, {0.026f, 0.045f, 0.026f}, {0.62f, 0.52f, 0.40f}));
	Stump = Attach(Flesh, Neck, *Library);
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

UProceduralMeshComponent* UCharacterView::Attach(const FBlockMesh& Triangles, FName Bone, USurfaceLibrary& Surfaces)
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
	return Worn;
}

void UCharacterView::Show(const Hacker& Who, float Seconds)
{
	const FTransform Place = FUnits::Transform(translation(Who.body.feet()) * rotation_y(Who.body.yaw()));
	if (!IsSimulatingPhysics()) SetWorldLocationAndRotation(Place.GetLocation(), Place.GetRotation() * Ahead);
	if (!Who.alive())
	{
		if (Gun) Gun->Show(0, false, Seconds);
		if (Who.headless) Behead();
		Fall();
		return;
	}
	Walk(Who.body, Seconds);
	if (Who.crouch > 0.5f) Crouch();
	else if (Gun) WalkArmed(Who.shooting());
	if (!Gun) return;
	Gun->Show(Who.flash, Who.bullets > 0, Seconds);
}

void UCharacterView::Show(const Lolo& Who, bool bCarried, float Seconds)
{
	const FTransform Place = FUnits::Transform(CharacterModel::place(Who, bCarried));
	SetWorldTransform(FTransform(Place.GetRotation() * Ahead, Place.GetLocation(), Place.GetScale3D()));
	Axe->SetHiddenInGame(!Who.has_axe(), true);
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
		Crouch();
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

void UCharacterView::Crouch()
{
	if (Playing == Crouching) return;
	Playing = Crouching;
	SetPlayRate(1);
	PlayAnimation(Crouching, true);
}

void UCharacterView::Play(UAnimSequence* Animation)
{
	if (Playing == Animation) return;
	Playing = Animation;
	SetPlayRate(1);
	PlayAnimation(Animation, false);
}
