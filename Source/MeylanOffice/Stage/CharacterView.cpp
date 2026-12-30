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

void UCharacterView::DressHacker(HackerKind Kind, USurfaceLibrary& Surfaces)
{
	SetSkeletalMesh(Load<USkeletalMesh>(TEXT("Meshes/SKM_Manny_Simple")));
	Walking = Load<UBlendSpace>(TEXT("Anims/Unarmed/BS_Idle_Walk_Run"));
	const CharacterModel Drawn = CharacterModel::hacker(Kind);
	Paint(FLinearColor(Drawn.clothes().x, Drawn.clothes().y, Drawn.clothes().z), 0.75f);
	Wear(Drawn, Surfaces);
	SetRelativeScale3D(FVector(HackerSpec::of(Kind).size));
}

void UCharacterView::DressLolo(USurfaceLibrary& Surfaces)
{
	SetSkeletalMesh(Load<USkeletalMesh>(TEXT("Meshes/SKM_Quinn_Simple")));
	Walking = Load<UBlendSpace>(TEXT("Anims/Unarmed/BS_Idle_Walk_Run"));
	Hanging = Load<UAnimSequence>(TEXT("Anims/Unarmed/Jump/MM_Fall_Loop"));
	for (const TCHAR* Name : {TEXT("01"), TEXT("02")}) Punches.Add(Load<UAnimSequence>(FString(TEXT("Anims/Unarmed/Attack/MM_Attack_")) + Name));
	Crouching = Load<UAnimSequence>(TEXT("Anims/Unarmed/Jump/MM_Land"));
	Paint(FLinearColor(0.35f, 0.52f, 0.85f), 0.7f);
	Wear(CharacterModel::lolo(), Surfaces);
}

void UCharacterView::Wear(const CharacterModel& Drawn, USurfaceLibrary& Surfaces)
{
	FBlockMesh OnNeck, OnChest;
	if (Drawn.face()) OnNeck.Add(*Drawn.face(), true);
	for (const Box& Block : Drawn.boxes()) OnNeck.Add(Block);
	Attach(OnNeck, TEXT("neck_02"), Surfaces);
	HideBoneByName(TEXT("head"), PBO_None);
	if (Drawn.chest().empty()) return;
	for (const Box& Block : Drawn.chest()) OnChest.Add(Block);
	Attach(OnChest, TEXT("spine_04"), Surfaces);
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
	// The space of the drawing looks along +X, the one of the mannequin along +Y; its neck is 144 cm high.
	const FTransform Drawing(Ahead.Inverse(), FVector(0, 0, PlaceOf(TEXT("neck_02")).GetLocation().Z - 144));
	Worn->SetupAttachment(this, Bone);
	Worn->SetRelativeTransform(Drawing.GetRelativeTransform(PlaceOf(Bone)));
	Worn->RegisterComponent();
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
	if (UAnimSingleNodeInstance* Node = GetSingleNodeInstance()) Node->SetBlendSpacePosition(FVector(0, Speed / GetComponentScale().X, 0));  // direction, then speed: long legs make fewer steps
}

void UCharacterView::Play(UAnimSequence* Animation)
{
	if (Playing == Animation) return;
	Playing = Animation;
	SetPlayRate(1);
	PlayAnimation(Animation, false);
}
