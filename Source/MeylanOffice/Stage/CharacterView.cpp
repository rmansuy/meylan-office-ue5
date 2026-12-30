#include "Stage/CharacterView.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Stage/BlockMesh.h"
#include "Stage/Units.h"
#include "looks/character_model.h"

namespace
{
const FString Mannequins = TEXT("/Game/Characters/Mannequins/");

template <typename T>
T* Load(const FString& Name)
{
	return LoadObject<T>(nullptr, *(Mannequins + Name + TEXT(".") + FPaths::GetBaseFilename(Name)));
}

constexpr float CrouchTime = 0.15f;  // of a landing: the knees are bent

// The mannequins look to the right of their component.
const FQuat Ahead(FVector::UpVector, -UE_HALF_PI);
}

UCharacterView::UCharacterView()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetAnimationMode(EAnimationMode::AnimationSingleNode);
	bCastDynamicShadow = true;
}

void UCharacterView::DressHacker(USurfaceLibrary& Surfaces)
{
	SetSkeletalMesh(Load<USkeletalMesh>(TEXT("Meshes/SKM_Manny_Simple")));
	Walking = Load<UBlendSpace>(TEXT("Anims/Unarmed/BS_Idle_Walk_Run"));
	Paint(FLinearColor(0.02f, 0.023f, 0.03f), 0.75f);
	WearHead(CharacterModel::hacker(Hacker()), Surfaces);
}

void UCharacterView::DressLolo(USurfaceLibrary& Surfaces)
{
	SetSkeletalMesh(Load<USkeletalMesh>(TEXT("Meshes/SKM_Quinn_Simple")));
	Walking = Load<UBlendSpace>(TEXT("Anims/Unarmed/BS_Idle_Walk_Run"));
	Hanging = Load<UAnimSequence>(TEXT("Anims/Unarmed/Jump/MM_Fall_Loop"));
	for (const TCHAR* Name : {TEXT("01"), TEXT("02")}) Punches.Add(Load<UAnimSequence>(FString(TEXT("Anims/Unarmed/Attack/MM_Attack_")) + Name));
	Crouching = Load<UAnimSequence>(TEXT("Anims/Unarmed/Jump/MM_Land"));
	Paint(FLinearColor(0.35f, 0.52f, 0.85f), 0.7f);
	WearHead(CharacterModel::lolo(Lolo(), false, true), Surfaces);
}

void UCharacterView::WearHead(const CharacterModel& Drawn, USurfaceLibrary& Surfaces)
{
	FBlockMesh Triangles;
	if (Drawn.face()) Triangles.Add(*Drawn.face(), true);
	for (const Box& Block : Drawn.boxes())
		if (Block.min.y > 1.36f) Triangles.Add(Block);
	Head = NewObject<UProceduralMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Triangles.Show(*Head, Surfaces);
	const FName Neck = TEXT("neck_02");
	const FReferenceSkeleton& Bones = GetSkeletalMeshAsset()->GetRefSkeleton();
	FTransform InBody = FTransform::Identity;
	for (int32 Bone = Bones.FindBoneIndex(Neck); Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone)) InBody *= Bones.GetRefBonePose()[Bone];
	// The space of the head looks along +X, the one of the mannequin along +Y.
	const FTransform Drawing(Ahead.Inverse(), FVector(0, 0, InBody.GetLocation().Z - 144));
	Head->SetupAttachment(this, Neck);
	Head->SetRelativeTransform(Drawing.GetRelativeTransform(InBody));
	Head->RegisterComponent();
	HideBoneByName(TEXT("head"), PBO_None);
}

void UCharacterView::Paint(FLinearColor Color, float Roughness)
{
	for (int32 I = 0; I < GetNumMaterials(); ++I)
		if (UMaterialInstanceDynamic* Material = CreateDynamicMaterialInstance(I))
		{
			Material->SetVectorParameterValue(TEXT("Paint Tint"), Color);
			Material->SetVectorParameterValue(TEXT("LogoTint"), FLinearColor::Black);
			Material->SetScalarParameterValue(TEXT("MetalPaintRoughness"), Roughness);
			Material->SetScalarParameterValue(TEXT("MetalPaintMetallic"), 0);
		}
}

void UCharacterView::Show(const Hacker& Who, float Seconds)
{
	if (!Who.alive())
	{
		Fall();
		return;
	}
	const FTransform Place = FUnits::Transform(translation(Who.body.feet()) * rotation_y(Who.body.yaw()));
	SetWorldLocationAndRotation(Place.GetLocation(), Place.GetRotation() * Ahead);
	Walk(Who.body, Seconds);
}

void UCharacterView::Show(const Lolo& Who, bool bCarried, float Seconds)
{
	const FTransform Place = FUnits::Transform(CharacterModel::lolo(Who, bCarried, true).placement());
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

void UCharacterView::Fall()
{
	if (IsSimulatingPhysics()) return;
	SetCollisionProfileName(TEXT("Ragdoll"));
	SetSimulatePhysics(true);
	// Pushed backwards by the shot; the mannequin looks along its Y axis.
	AddImpulse(GetRightVector() * -220, TEXT("spine_03"), true);
}

void UCharacterView::Walk(const Character& Body, float Seconds)
{
	const FVector Place = FUnits::Place(Body.feet());
	const float Now = Seconds > 0 ? FMath::Min(FVector::Dist2D(Place, LastPlace) / Seconds, 600.0) : 0;
	LastPlace = Place;
	Speed = FMath::FInterpTo(Speed, Now, Seconds, 8);
	if (Playing != Walking)
	{
		Playing = Walking;
		SetPlayRate(1);
		PlayAnimation(Walking, true);
	}
	if (UAnimSingleNodeInstance* Node = GetSingleNodeInstance()) Node->SetBlendSpacePosition(FVector(0, Speed, 0));  // direction, then speed
}

void UCharacterView::Play(UAnimSequence* Animation)
{
	if (Playing == Animation) return;
	Playing = Animation;
	SetPlayRate(1);
	PlayAnimation(Animation, false);
}
