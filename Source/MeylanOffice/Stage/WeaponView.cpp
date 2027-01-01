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
#include "Stage/PosedBones.h"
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
// They are drawn larger than they are, from what the left hand holds.
constexpr double ShotgunSize = 1.3, MachineGunSize = 1.3;
// The left shoulder goes down and back, in the space of the mannequin: as far as the arm can reach.
// For the handle of the machine gun the arm comes from below, or it would hide the hand.
const FVector Lower(8, -10, -17), LowerForHandle(8, 10, -32);
const FName RightGrip(TEXT("HandGrip_R")), RightArm(TEXT("upperarm_r"));
// Where the left hand takes the bar of the front handle of the machine gun, in its space, and where the knuckles are from it.
const FVector FrontHandle(38.7, -2, -2.3), OverHandle(-1.5, 0, 2);
// The hand follows the forearm, or the wrist would look broken.
const FRotator HandTurned(30, 18, 0);
// Of the axe in the two hands: it leans forwards and to the left.
const FRotator AxeLeans(-20, 0, -20);
const FVector AxeGrip(1, 0, -3);
constexpr double BladeTurned = -48;  // degrees around the handle: its side is seen
constexpr float FlashLight = 9000;
}

UWeaponView::UWeaponView() { SetRelativeScale3D(FVector(Smaller)); }

USkeletalMeshComponent* UWeaponView::MakeArms()
{
	USkeletalMeshComponent* Made = NewObject<USkeletalMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Made->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCastShadow(false);
	Made->SetReceivesDecals(false);  // the blood of the walls
	Made->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Made->SetupAttachment(this);
	Made->RegisterComponent();
	UCharacterView::PaintPlayer(*Made);
	return Made;
}

void UWeaponView::Make()
{
	AActor* Owner = GetOwner();
	Arms = MakeArms();
	LongArms = MakeArms();
	HoldPistol = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Pistol/MF_Pistol_Idle_ADS.MF_Pistol_Idle_ADS"));
	HoldRifle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS"));
	Bones = NewObject<UPosedBones>(Owner, NAME_None, RF_Transient);
	Bones->SetSkinnedAssetAndUpdate(Arms->GetSkeletalMeshAsset());
	Bones->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bones->SetHiddenInGame(true);
	Bones->SetupAttachment(this);
	Bones->RegisterComponent();
	for (const TCHAR* Bone : {TEXT("neck_01"), TEXT("thigh_l"), TEXT("thigh_r")})
		for (USkinnedMeshComponent* One : std::initializer_list<USkinnedMeshComponent*>{Arms, LongArms, Bones}) One->HideBoneByName(Bone, PBO_None);
	LongArms->SetLeaderPoseComponent(Bones);

	for (TObjectPtr<UPartsView>* Made : {&Pistol, &Shotgun, &MachineGun, &Axe})
	{
		*Made = NewObject<UPartsView>(Owner, NAME_None, RF_Transient);
		(*Made)->bShadows = false;
		(*Made)->SetupAttachment(Arms, RightGrip);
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
	const bool bShort = Kind == WeaponKind::Pistol || Kind == WeaponKind::Axe;
	Arms->PlayAnimation(bShort ? HoldPistol : HoldRifle, true);
	if (!bShort) HoldLong(Kind);
}

void UWeaponView::HoldLong(WeaponKind Kind)
{
	const FName Shoulder(TEXT("clavicle_l")), Arm(TEXT("upperarm_l")), Forearm(TEXT("lowerarm_l")), Hand(TEXT("hand_l"));
	for (USkinnedMeshComponent* One : std::initializer_list<USkinnedMeshComponent*>{LongArms, Bones}) One->UnHideBoneByName(RightArm);
	Arms->TickAnimation(0, false);
	Arms->RefreshBoneTransforms();
	Bones->CopyPoseFromSkeletalComponent(Arms);
	FVector Held = Bones->Where(Hand);
	FQuat Turned = Bones->Turned(Hand);
	if (!bPlaced)
	{
		// Larger, without leaving the left hand. They do not follow the right one any more: it does not move alone.
		bPlaced = true;
		const FTransform Grip = Arms->GetSocketTransform(RightGrip, RTS_Component);
		const FVector Left = Grip.InverseTransformPosition(Held);
		const auto Place = [&](USceneComponent& Weapon, double Size) {
			const FTransform InBody = Weapon.GetRelativeTransform() * FTransform(FQuat::Identity, Left * (1 - Size), FVector(Size)) * Grip;
			Weapon.AttachToComponent(LongArms, FAttachmentTransformRules::KeepRelativeTransform);
			Weapon.SetRelativeTransform(InBody);
		};
		Place(*Shotgun, ShotgunSize);
		Place(*MachineGun, MachineGunSize);
	}
	if (Kind == WeaponKind::MachineGun)
	{
		// The knuckles over the bar of its front handle, the fingers around it.
		const FTransform Weapon = MachineGun->GetRelativeTransform();
		const FVector Fingers = Weapon.TransformVectorNoScale(HandTurned.Vector()), Aside = Weapon.TransformVectorNoScale(HandTurned.RotateVector(FVector(0, -1, 0)));
		const FVector Middle = Bones->Where(TEXT("middle_01_l"));
		const FQuat Now = FRotationMatrix::MakeFromXY(Middle - Held, Bones->Where(TEXT("pinky_01_l")) - Bones->Where(TEXT("index_01_l"))).ToQuat();
		const FQuat Turn = FRotationMatrix::MakeFromXY(Fingers, Aside).ToQuat() * Now.Inverse();
		Held = Weapon.TransformPosition(FrontHandle) + Turn.RotateVector(Held - Middle) + Weapon.TransformVectorNoScale(OverHandle);
		Turned = Turn * Turned;
	}
	Bones->SetBoneLocationByName(Shoulder, Bones->Where(Shoulder) + (Kind == WeaponKind::MachineGun ? LowerForHandle : Lower), EBoneSpaces::ComponentSpace);
	Bones->Reach(Arm, Forearm, Hand, Held, FVector(Kind == WeaponKind::MachineGun ? 0.1 : 0.5, 0, -1));
	Bones->SetBoneRotationByName(Hand, Turned.Rotator(), EBoneSpaces::ComponentSpace);
	// The right hand is behind the machine gun, too low to be seen.
	if (Kind == WeaponKind::MachineGun)
		for (USkinnedMeshComponent* One : std::initializer_list<USkinnedMeshComponent*>{LongArms, Bones}) One->HideBoneByName(RightArm, PBO_None);
	Bones->RefreshBoneTransforms();  // now, not in the next picture
}

void UWeaponView::Show(const WeaponModel& Now, int32 Shot)
{
	if (!Arms) Make();
	Take(Now.kind());
	const FVector Grip = Now.kind() == WeaponKind::Pistol || Now.kind() == WeaponKind::Axe ? PistolGrip : RifleGrip;
	const FQuat Side = FQuat(FVector::UpVector, -WeaponModel::aside(Now.kind())) * Ahead;
	const FTransform AtRest(Side, FUnits::Place(WeaponModel::rest(Now.kind())) - Side.RotateVector(Grip));
	const bool bLong = Now.kind() == WeaponKind::Shotgun || Now.kind() == WeaponKind::MachineGun;
	(bLong ? LongArms : Arms)->SetRelativeTransform(AtRest * FUnits::Transform(Now.moved()));
	if (Now.kind() == WeaponKind::Pistol) Pistol->Show(PistolModel(Now.slide_back()).parts());
	if (Now.kind() == WeaponKind::Shotgun) Shotgun->Show(ShotgunModel(Now.pump_back()).parts());
	if (Now.kind() == WeaponKind::Axe)
	{
		const FQuat Turned = FQuat(FRotator(-FMath::RadiansToDegrees(Now.wrist()), 0, 0)) * FQuat(AxeLeans) * FQuat(FRotator(0, BladeTurned, 0));
		Axe->SetRelativeTransform(FTransform(Turned, AxeGrip) * FTransform(FRotator(0, 90, 0)));
		Axe->Show(AxeModel(AxeModel::Owner::Player).parts());
	}
	if (Now.kind() == WeaponKind::MachineGun) MachineGun->Show(MachineGunModel(Now.turned()).parts());

	Arms->SetVisibility(!bLong);
	LongArms->SetVisibility(bLong);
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
	LongArms->SetVisibility(false, true);
	Flash->SetVisibility(false);
	Light->SetIntensity(0);
}
