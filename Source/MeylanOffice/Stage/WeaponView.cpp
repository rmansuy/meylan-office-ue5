#include "Stage/WeaponView.h"

#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stage/Units.h"
#include "looks/weapon_model.h"

namespace
{
// Drawn smaller and closer: it looks the same, without going into the walls.
constexpr float Smaller = 0.35f;
// The top of the grip in the space of the mannequin, which looks along +Y, when it aims.
const FVector GripOfBody(-11.6, 42.9, 148.3);
const FQuat Ahead(FVector::UpVector, -UE_HALF_PI);
constexpr double SlideWay = 3.6;    // centimetres
constexpr double FlashSize = 0.34;  // metres
constexpr float FlashLight = 9000;
}

UWeaponView::UWeaponView() { SetRelativeScale3D(FVector(Smaller)); }

void UWeaponView::Make()
{
	AActor* Owner = GetOwner();
	Arms = NewObject<USkeletalMeshComponent>(Owner, NAME_None, RF_Transient);
	Arms->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Arms->SetCastShadow(false);
	Arms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Arms->SetupAttachment(this);
	Arms->RegisterComponent();
	Arms->PlayAnimation(LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Pistol/MF_Pistol_Idle_ADS.MF_Pistol_Idle_ADS")), true);
	for (const TCHAR* Bone : {TEXT("neck_01"), TEXT("thigh_l"), TEXT("thigh_r")}) Arms->HideBoneByName(Bone, PBO_None);
	for (int32 I = 0; I < Arms->GetNumMaterials(); ++I)
		if (UMaterialInstanceDynamic* Material = Arms->CreateDynamicMaterialInstance(I))
		{
			Material->SetVectorParameterValue(TEXT("Paint Tint"), FLinearColor(0.035f, 0.045f, 0.06f));
			Material->SetVectorParameterValue(TEXT("LogoTint"), FLinearColor::Black);
			Material->SetScalarParameterValue(TEXT("MetalPaintRoughness"), 0.7f);
			Material->SetScalarParameterValue(TEXT("MetalPaintMetallic"), 0);
		}

	Pistol = NewObject<UPoseableMeshComponent>(Owner, NAME_None, RF_Transient);
	Pistol->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Weapons/Pistol/Meshes/SKM_Pistol.SKM_Pistol")));
	if (UMaterialInstanceDynamic* Material = Pistol->CreateDynamicMaterialInstance(0)) Material->SetVectorParameterValue(TEXT("Team.WeaponTint"), FLinearColor(0.05f, 0.055f, 0.065f));
	Pistol->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pistol->SetCastShadow(false);
	Pistol->SetupAttachment(Arms, TEXT("HandGrip_R"));
	Pistol->RegisterComponent();
	SlideAtRest = Pistol->GetBoneLocationByName(TEXT("Slide"), EBoneSpaces::ComponentSpace);

	Flash = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
	Flash->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Flame = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Flash.M_Flash")), this);
	Flash->SetMaterial(0, Flame);
	Flash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flash->SetCastShadow(false);
	Flash->SetupAttachment(this);
	Flash->RegisterComponent();

	Light = NewObject<UPointLightComponent>(Owner, NAME_None, RF_Transient);
	Light->SetLightColor(FLinearColor(1.0f, 0.57f, 0.23f));
	Light->SetAttenuationRadius(900);
	Light->SetCastShadows(false);
	Light->SetupAttachment(this);
	Light->RegisterComponent();
}

FVector UWeaponView::GetMuzzle() const
{
	return Pistol ? GetComponentTransform().InverseTransformPosition(Pistol->GetSocketLocation(TEXT("Muzzle"))) : FVector::ZeroVector;
}

void UWeaponView::Show(const WeaponModel& Now, int32 Shot)
{
	if (!Arms) Make();
	const FTransform AtRest(Ahead, FUnits::Place(WeaponModel::rest()) - Ahead.RotateVector(GripOfBody));
	Arms->SetRelativeTransform(AtRest * FUnits::Transform(Now.moved()));
	Pistol->SetBoneLocationByName(TEXT("Slide"), SlideAtRest - FVector(0, SlideWay * Now.slide_back(), 0), EBoneSpaces::ComponentSpace);

	const float Strength = Now.flash();
	Arms->SetVisibility(true, true);
	Flash->SetVisibility(Strength > 0);
	Light->SetIntensity(FlashLight * Strength);
	if (Strength <= 0) return;
	const FVector Muzzle = GetMuzzle();
	// Towards the eyes, and turned differently each time.
	Flash->SetRelativeLocationAndRotation(Muzzle, FQuat(FVector::ForwardVector, Shot * 2.4) * FQuat(FRotator(90, 0, 0)));
	Flash->SetRelativeScale3D(FVector(FlashSize * (0.6 + 0.4 * Strength)));
	Flame->SetScalarParameterValue(TEXT("Strength"), Strength);
	Flame->SetScalarParameterValue(TEXT("Points"), 5 + Shot % 3);
	Light->SetRelativeLocation(Muzzle / Smaller);  // the light is where the muzzle seems to be
}

void UWeaponView::Hide()
{
	if (!Arms) return;
	Arms->SetVisibility(false, true);
	Flash->SetVisibility(false);
	Light->SetIntensity(0);
}
