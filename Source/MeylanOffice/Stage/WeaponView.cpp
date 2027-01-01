#include "Stage/WeaponView.h"

#include <initializer_list>

#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stage/CharacterView.h"
#include "Stage/PartsView.h"
#include "Stage/Units.h"
#include "looks/axe_model.h"
#include "looks/machine_gun_model.h"
#include "looks/pistol_model.h"
#include "looks/shotgun_model.h"
#include "looks/weapon_model.h"

namespace
{
// Drawn smaller and closer: it looks the same, without going into the walls.
constexpr float Smaller = 0.35f;
// The top of the grip in the space of the mannequin, which looks along +Y, when it aims.
const FVector PistolGrip(-11.6, 42.9, 148.3);
const FVector RifleGrip(-14.9, 14.9, 139.6);
const FQuat Ahead(FVector::UpVector, -UE_HALF_PI);
// Of the long weapons in the right hand, so that the left one holds them too.
const FTransform InHands(FRotator(0, -4, 0), FVector(3, 0, -1));
// Then each one moves, to have what the left hand holds in it: the pump, the front handle.
const FVector PumpInHand(0, -1.5, -3.5), HandleInHand(0, -5, 3);
// Of the axe in the two hands: it leans forwards and to the left.
const FRotator AxeLeans(-20, 0, -20);
const FVector AxeGrip(1, 0, -3);
constexpr double BladeTurned = -48;  // degrees around the handle: its side is seen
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
	Arms->SetReceivesDecals(false);  // the blood of the walls
	Arms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Arms->SetupAttachment(this);
	Arms->RegisterComponent();
	HoldPistol = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Pistol/MF_Pistol_Idle_ADS.MF_Pistol_Idle_ADS"));
	HoldRifle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS"));
	for (const TCHAR* Bone : {TEXT("neck_01"), TEXT("thigh_l"), TEXT("thigh_r")}) Arms->HideBoneByName(Bone, PBO_None);
	UCharacterView::PaintPlayer(*Arms);

	for (TObjectPtr<UPartsView>* Made : {&Pistol, &Shotgun, &MachineGun, &Axe})
	{
		*Made = NewObject<UPartsView>(Owner, NAME_None, RF_Transient);
		(*Made)->bShadows = false;
		(*Made)->SetupAttachment(Arms, TEXT("HandGrip_R"));
		(*Made)->SetRelativeTransform(FTransform(FRotator(0, 90, 0)) * InHands);  // the weapons of Unreal look along +Y
		(*Made)->RegisterComponent();
	}
	Pistol->SetRelativeTransform(FTransform(FRotator(0, 90, 0), FVector(0, 0, 1)));
	Shotgun->SetRelativeTransform(FTransform(PumpInHand) * Shotgun->GetRelativeTransform());
	MachineGun->SetRelativeTransform(FTransform(HandleInHand) * MachineGun->GetRelativeTransform());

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

USceneComponent* UWeaponView::GetWeapon() const
{
	if (Taken == WeaponKind::Pistol) return Pistol;
	if (Taken == WeaponKind::Shotgun) return Shotgun;
	if (Taken == WeaponKind::Axe) return Axe;
	return MachineGun;
}

FVector UWeaponView::GetMuzzle() const
{
	if (!Arms) return FVector::ZeroVector;
	const Vec3 End = Taken == WeaponKind::Pistol ? PistolModel::muzzle() : Taken == WeaponKind::Shotgun ? ShotgunModel::muzzle() : MachineGunModel::muzzle();
	const FVector There = GetWeapon()->GetComponentTransform().TransformPosition(FUnits::Place(End));
	return GetComponentTransform().InverseTransformPosition(There);
}

void UWeaponView::Take(WeaponKind Kind)
{
	if (Taken == Kind) return;
	Taken = Kind;
	Arms->PlayAnimation(Kind == WeaponKind::Pistol || Kind == WeaponKind::Axe ? HoldPistol : HoldRifle, true);
}

void UWeaponView::Show(const WeaponModel& Now, int32 Shot)
{
	if (!Arms) Make();
	Take(Now.kind());
	const FVector Grip = Now.kind() == WeaponKind::Pistol || Now.kind() == WeaponKind::Axe ? PistolGrip : RifleGrip;
	const FTransform AtRest(Ahead, FUnits::Place(WeaponModel::rest(Now.kind())) - Ahead.RotateVector(Grip));
	Arms->SetRelativeTransform(AtRest * FUnits::Transform(Now.moved()));
	if (Now.kind() == WeaponKind::Pistol) Pistol->Show(PistolModel(Now.slide_back()).parts());
	if (Now.kind() == WeaponKind::Shotgun) Shotgun->Show(ShotgunModel(Now.pump_back()).parts());
	if (Now.kind() == WeaponKind::Axe)
	{
		const FQuat Turned = FQuat(FRotator(-FMath::RadiansToDegrees(Now.wrist()), 0, 0)) * FQuat(AxeLeans) * FQuat(FRotator(0, BladeTurned, 0));
		Axe->SetRelativeTransform(FTransform(Turned, AxeGrip) * FTransform(FRotator(0, 90, 0)));
		Axe->Show(AxeModel(AxeModel::Owner::Player).parts());
	}
	if (Now.kind() == WeaponKind::MachineGun) MachineGun->Show(MachineGunModel(Now.turned()).parts());

	Arms->SetVisibility(true);
	for (USceneComponent* Weapon : std::initializer_list<USceneComponent*>{Pistol, Shotgun, MachineGun, Axe}) Weapon->SetVisibility(Weapon == GetWeapon(), true);
	ShowFlash(Now, Shot);
}

void UWeaponView::ShowFlash(const WeaponModel& Now, int32 Shot)
{
	const float Strength = Now.flash();
	Flash->SetVisibility(Strength > 0);
	Light->SetIntensity(FlashLight * Strength);
	if (Strength <= 0) return;
	const FVector Muzzle = GetMuzzle();
	// Towards the eyes, and turned differently each time.
	Flash->SetRelativeLocationAndRotation(Muzzle, FQuat(FVector::ForwardVector, Shot * 2.4) * FQuat(FRotator(90, 0, 0)));
	Flash->SetRelativeScale3D(FVector(Now.flash_size() * (0.6 + 0.4 * Strength)));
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
