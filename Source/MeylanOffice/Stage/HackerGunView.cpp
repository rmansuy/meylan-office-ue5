#include "Stage/HackerGunView.h"

#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stage/PartsView.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"
#include "looks/machine_gun_model.h"
#include "looks/shotgun_model.h"

namespace
{
const FName Hand(TEXT("Bip01-R-Hand")), Knuckle(TEXT("Bip01-R-Finger2"));
constexpr double InPalm = 3;       // centimetres
constexpr float FlashLight = 6000;
constexpr float BarrelSpeed = 25;  // radians per second
}

FTransform UHackerGunView::InHand(const USkeletalMeshComponent& Body)
{
	const FTransform Wrist = Body.GetSocketTransform(Hand, RTS_Component), Fingers = Body.GetSocketTransform(Knuckle, RTS_Component);
	const FQuat Straight(FRotator(0, 90, 0));  // the bodies look along +Y
	const FVector Grip = FMath::Lerp(Wrist.GetLocation(), Fingers.GetLocation(), 0.8) - Straight.GetRightVector() * InPalm;
	return FTransform(Straight, Grip).GetRelativeTransform(Wrist);
}

void UHackerGunView::Take(WeaponKind Kind, USkeletalMeshComponent& Body, USurfaceLibrary& Surfaces)
{
	Taken = Kind;
	Library = &Surfaces;
	SetupAttachment(&Body, Hand);
	SetRelativeTransform(InHand(Body));
	RegisterComponent();
	AActor* Owner = GetOwner();
	if (Kind == WeaponKind::Pistol)
	{
		USkeletalMeshComponent* Pistol = NewObject<USkeletalMeshComponent>(Owner, NAME_None, RF_Transient);
		Pistol->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Weapons/Pistol/Meshes/SKM_Pistol.SKM_Pistol")));
		if (UMaterialInstanceDynamic* Material = Pistol->CreateDynamicMaterialInstance(0)) Material->SetVectorParameterValue(TEXT("Team.WeaponTint"), FLinearColor(0.05f, 0.055f, 0.065f));
		Pistol->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pistol->SetupAttachment(this);
		Pistol->SetRelativeRotation(FRotator(0, -90, 0));  // the weapons of Unreal look along +Y
		Pistol->RegisterComponent();
	}
	else
	{
		Blocks = NewObject<UPartsView>(Owner, NAME_None, RF_Transient);
		Blocks->SetupAttachment(this);
		Blocks->RegisterComponent();
	}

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
	if (Taken == WeaponKind::Pistol) return FVector(20, 0, 5);
	return FUnits::Place(Taken == WeaponKind::Shotgun ? ShotgunModel::muzzle() : MachineGunModel::muzzle());
}

void UHackerGunView::Show(float Flash, bool bShooting, float Seconds)
{
	if (bShooting) Turned = FMath::Fmod(Turned + BarrelSpeed * Seconds, UE_TWO_PI);
	if (Blocks && Taken == WeaponKind::Shotgun) Blocks->Show(ShotgunModel(0).parts(), *Library);
	if (Blocks && Taken == WeaponKind::MachineGun) Blocks->Show(MachineGunModel(Turned).parts(), *Library);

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
