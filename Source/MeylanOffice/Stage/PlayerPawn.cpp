#include "Stage/PlayerPawn.h"

#include <initializer_list>

#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Stage/Units.h"
#include "Stage/WeaponView.h"
#include "looks/weapon_model.h"

namespace
{
constexpr float RadiansPerPoint = 0.0025f;
constexpr float HalfFieldOfView = 0.6f;  // vertical, in radians
}

APlayerPawn::APlayerPawn()
{
	RootComponent = View = CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
	Weapon = CreateDefaultSubobject<UWeaponView>(TEXT("Weapon"));
	Weapon->SetupAttachment(View);
	// Each computer only needs the one of its own player: the bodies of the others are shown by the MissionActor.
	PrimaryActorTick.bCanEverTick = true;
	bOnlyRelevantToOwner = true;
	SetReplicatingMovement(false);
}

void APlayerPawn::Tick(float Seconds)
{
	Super::Tick(Seconds);
	SetActorHiddenInGame(!IsLocallyControlled());
}

Controls APlayerPawn::ReadControls(bool bOver) const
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
	Wanted.reload = !bOver && Down({EKeys::R}) > 0;
	Wanted.grenade = !bOver && Player->WasInputKeyJustPressed(EKeys::G);
	Wanted.restart = bOver && Player->WasInputKeyJustPressed(EKeys::R);
	if (Player->WasInputKeyJustPressed(EKeys::BackSpace)) Wanted.restart = true;
	// The digits of a QWERTY keyboard, then the same keys of an AZERTY one.
	if (Down({EKeys::One, EKeys::NumPadOne, EKeys::Ampersand}) > 0) Wanted.take = WeaponKind::Pistol;
	if (Down({EKeys::Two, EKeys::NumPadTwo, EKeys::E_AccentAigu}) > 0) Wanted.take = WeaponKind::Shotgun;
	if (Down({EKeys::Three, EKeys::NumPadThree, EKeys::Quote}) > 0) Wanted.take = WeaponKind::MachineGun;
	if (Down({EKeys::Four, EKeys::NumPadFour, EKeys::Apostrophe}) > 0) Wanted.take = WeaponKind::Axe;
	if (Player->WasInputKeyJustPressed(EKeys::MouseScrollDown)) Wanted.next_weapon = 1;
	if (Player->WasInputKeyJustPressed(EKeys::MouseScrollUp)) Wanted.next_weapon = -1;
	float X = 0, Y = 0;
	Player->GetInputMouseDelta(X, Y);
	// Unreal already multiplies the movement by its own sensitivity, 0.07.
	Wanted.turn = X / 0.07f * RadiansPerPoint;
	Wanted.look_up = Y / 0.07f * RadiansPerPoint;
	return Wanted;
}

Spectator::Orders APlayerPawn::ReadOrders() const
{
	Spectator::Orders Wanted;
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player) return Wanted;
	Wanted.fly = ReadControls(false);
	Wanted.next = Player->WasInputKeyJustPressed(EKeys::LeftMouseButton) - Player->WasInputKeyJustPressed(EKeys::RightMouseButton);
	Wanted.change_view = Player->WasInputKeyJustPressed(EKeys::V);
	// The digits, then the same keys of an AZERTY keyboard.
	const FKey Digits[][3] = {{EKeys::One, EKeys::NumPadOne, EKeys::Ampersand}, {EKeys::Two, EKeys::NumPadTwo, EKeys::E_AccentAigu}, {EKeys::Three, EKeys::NumPadThree, EKeys::Quote}, {EKeys::Four, EKeys::NumPadFour, EKeys::Apostrophe},
		{EKeys::Five, EKeys::NumPadFive, EKeys::LeftParantheses}, {EKeys::Six, EKeys::NumPadSix, EKeys::Section}, {EKeys::Seven, EKeys::NumPadSeven, EKeys::E_AccentGrave}, {EKeys::Eight, EKeys::NumPadEight, EKeys::Exclamation}};
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Digits)); ++I)
		for (const FKey& Key : Digits[I])
			if (Player->WasInputKeyJustPressed(Key)) Wanted.player = I;
	return Wanted;
}

void APlayerPawn::Show(const Game& Now, const Camera& Eyes, bool bWeapon, USurfaceLibrary& Surfaces)
{
	SetActorLocationAndRotation(FUnits::Place(Eyes.position), FUnits::Look(Eyes.yaw, Eyes.pitch));
	FVector2D Screen(16, 9);
	if (const UGameViewportClient* Window = GetWorld()->GetGameViewport()) Window->GetViewportSize(Screen);
	const double Aspect = Screen.Y > 0 ? Screen.X / Screen.Y : 16.0 / 9;
	View->SetFieldOfView(FMath::RadiansToDegrees(2 * FMath::Atan(FMath::Tan(HalfFieldOfView) * Aspect)));

	if (bWeapon && !Now.health().down() && !Now.hands_full()) Weapon->Show(WeaponModel(Now), Now.shots());
	else Weapon->Hide();
}
