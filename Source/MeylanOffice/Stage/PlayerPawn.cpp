#include "Stage/PlayerPawn.h"

#include <initializer_list>

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Stage/PartsView.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"
#include "looks/weapon_model.h"

namespace
{
constexpr float RadiansPerPoint = 0.0025f;
constexpr float HalfFieldOfView = 0.6f;  // vertical, in radians
// The weapon is drawn smaller and closer: it looks the same, without going into the walls.
constexpr float WeaponScale = 0.35f;
}

APlayerPawn::APlayerPawn()
{
	RootComponent = View = CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
	Weapon = CreateDefaultSubobject<UPartsView>(TEXT("Weapon"));
	Weapon->SetupAttachment(View);
	Weapon->SetRelativeScale3D(FVector(WeaponScale));
	Weapon->bShadows = false;
	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(View);
	Flash->SetLightColor(FLinearColor(1.0f, 0.57f, 0.23f));
	Flash->SetAttenuationRadius(900);
	Flash->SetCastShadows(false);
	Flash->SetIntensity(0);
}

Controls APlayerPawn::ReadControls() const
{
	Controls Wanted;
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player) return Wanted;
	const auto Down = [&](std::initializer_list<FKey> Keys) {
		for (const FKey& Key : Keys)
			if (Player->IsInputKeyDown(Key)) return 1.0f;
		return 0.0f;
	};
	// The same places on a QWERTY and on an AZERTY keyboard, and the arrows.
	Wanted.advance = Down({EKeys::W, EKeys::Z, EKeys::Up}) - Down({EKeys::S, EKeys::Down});
	Wanted.strafe = Down({EKeys::D, EKeys::Right}) - Down({EKeys::A, EKeys::Q, EKeys::Left});
	Wanted.jump = Down({EKeys::SpaceBar}) > 0;
	Wanted.run = Down({EKeys::LeftShift, EKeys::RightShift}) > 0;
	Wanted.shoot = Down({EKeys::LeftMouseButton}) > 0;
	Wanted.restart = Down({EKeys::R}) > 0;
	float X = 0, Y = 0;
	Player->GetInputMouseDelta(X, Y);
	// Unreal already multiplies the movement by its own sensitivity, 0.07.
	Wanted.turn = X / 0.07f * RadiansPerPoint;
	Wanted.look_up = Y / 0.07f * RadiansPerPoint;
	return Wanted;
}

void APlayerPawn::Show(const Game& Now, const Camera& Eyes, bool bWeapon, USurfaceLibrary& Surfaces)
{
	SetActorLocationAndRotation(FUnits::Place(Eyes.position), FUnits::Look(Eyes.yaw, Eyes.pitch));
	FVector2D Screen(16, 9);
	if (const UGameViewportClient* Window = GetWorld()->GetGameViewport()) Window->GetViewportSize(Screen);
	const double Aspect = Screen.Y > 0 ? Screen.X / Screen.Y : 16.0 / 9;
	View->SetFieldOfView(FMath::RadiansToDegrees(2 * FMath::Atan(FMath::Tan(HalfFieldOfView) * Aspect)));

	const WeaponModel Drawn(Now);
	Weapon->SetVisibility(bWeapon, true);
	if (bWeapon) Weapon->Show(Drawn.parts(), Surfaces);
	Flash->SetRelativeLocation(FUnits::Place(Drawn.muzzle()));
	Flash->SetIntensity(bWeapon ? 9000 * Drawn.flash() : 0);
}
