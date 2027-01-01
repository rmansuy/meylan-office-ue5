#include "Stage/HackerGunView.h"

#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stage/PartsView.h"
#include "Stage/Units.h"
#include "looks/axe_model.h"
#include "looks/machine_gun_model.h"
#include "looks/pistol_model.h"
#include "looks/shotgun_model.h"

namespace
{
const FName Hand(TEXT("Bip01-R-Hand")), Knuckle(TEXT("Bip01-R-Finger2"));
const FName PlayerHand(TEXT("hand_r")), PlayerKnuckle(TEXT("middle_01_r"));

bool IsPlayer(const USkeletalMeshComponent& Body) { return Body.GetBoneIndex(Hand) == INDEX_NONE; }
constexpr double InPalm = 3;       // centimetres
constexpr float FlashLight = 6000;
constexpr float BarrelSpeed = 25;  // radians per second
}

FTransform UHackerGunView::InHand(const USkeletalMeshComponent& Body)
{
	const FTransform Wrist = Body.GetSocketTransform(IsPlayer(Body) ? PlayerHand : Hand, RTS_Component);
	const FTransform Fingers = Body.GetSocketTransform(IsPlayer(Body) ? PlayerKnuckle : Knuckle, RTS_Component);
	const FQuat Straight(FRotator(0, 90, 0));  // the bodies look along +Y
	const FVector Grip = FMath::Lerp(Wrist.GetLocation(), Fingers.GetLocation(), 0.8) - Straight.GetRightVector() * InPalm;
	return FTransform(Straight, Grip).GetRelativeTransform(Wrist);
}

void UHackerGunView::Take(WeaponKind Kind, USkeletalMeshComponent& Body)
{
	Taken = Kind;
	SetupAttachment(&Body, IsPlayer(Body) ? PlayerHand : Hand);
	SetRelativeTransform(InHand(Body));
	RegisterComponent();
	AActor* Owner = GetOwner();
	Gun = NewObject<UPartsView>(Owner, NAME_None, RF_Transient);
	Gun->SetupAttachment(this);
	Gun->RegisterComponent();

	Fire = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
	Fire->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Flame = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Flash.M_Flash")), this);
	Fire->SetMaterial(0, Flame);
	Fire->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fire->SetCastShadow(false);
	Fire->SetupAttachment(this);
	Fire->RegisterComponent();

	Light = NewObject<UPointLightComponent>(Owner, NAME_None, RF_Transient);
	Light->SetLightColor(FLinearColor(1.0f, 0.57f, 0.23f));
	Light->SetAttenuationRadius(700);
	Light->SetCastShadows(false);
	Light->SetupAttachment(this);
	Light->SetRelativeLocation(GetMuzzle() + FVector(10, 0, 0));
	Light->RegisterComponent();
	Show(0, false, 0);
}

FVector UHackerGunView::GetMuzzle() const
{
	return FUnits::Place(Taken == WeaponKind::Pistol ? PistolModel::muzzle() : Taken == WeaponKind::Shotgun ? ShotgunModel::muzzle() : MachineGunModel::muzzle());
}

void UHackerGunView::Show(float Flash, bool bShooting, float Seconds)
{
	if (bShooting) Turned = FMath::Fmod(Turned + BarrelSpeed * Seconds, UE_TWO_PI);
	if (Taken == WeaponKind::Pistol) Gun->Show(PistolModel(0).parts());
	if (Taken == WeaponKind::Shotgun) Gun->Show(ShotgunModel(0).parts());
	if (Taken == WeaponKind::MachineGun) Gun->Show(MachineGunModel(Turned).parts());
	if (Taken == WeaponKind::Axe)
	{
		Gun->Show(AxeModel(AxeModel::Owner::Player).parts());
		Flash = 0;
	}

	if (Flash > LastFlash) ++Shots;
	LastFlash = Flash;
	Fire->SetVisibility(Flash > 0);
	Light->SetIntensity(FlashLight * Flash);
	if (Flash <= 0) return;
	// Seen from the front, turned differently each time.
	Fire->SetRelativeLocationAndRotation(GetMuzzle() + FVector(4, 0, 0), FQuat(FVector::ForwardVector, Shots * 2.4) * FQuat(FRotator(90, 0, 0)));
	Fire->SetRelativeScale3D(FVector((Taken == WeaponKind::Pistol ? 0.3 : 0.5) * (0.6 + 0.4 * Flash)));
	Flame->SetScalarParameterValue(TEXT("Strength"), Flash);
	Flame->SetScalarParameterValue(TEXT("Points"), 5 + Shots % 3);
}
