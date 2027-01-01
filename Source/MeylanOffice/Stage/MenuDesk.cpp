#include "Stage/MenuDesk.h"

#include "Components/AudioComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Sound/SoundWave.h"
#include "Stage/MenuView.h"
#include "UnrealClient.h"
#include "UnrealEngine.h"
#include "Widgets/SViewport.h"

namespace
{
constexpr float Fade = 1.5f;  // seconds for the music to come or go
constexpr int32 WindowWidth = 1600, WindowHeight = 900;  // when it is not the full screen
}

FString UMenuDesk::File() { return FPaths::ProjectSavedDir() / TEXT("settings.txt"); }

void UMenuDesk::Start(Menu::Page First)
{
	Shown = Menu(Settings::load(TCHAR_TO_UTF8(*File())));
	Shown.open(First);
	if (Shown.settings().full_screen) Apply();
	Applied = Shown.settings();
}

Menu::Action UMenuDesk::Tick(APlayerController& Player, float Seconds)
{
	const bool bWasOpen = IsOpen();
	Menu::Action Done = Menu::Action::None;
	if (IsOpen()) Done = ReadKeys(Player);
	else if (Player.WasInputKeyJustPressed(EKeys::Escape) || Player.WasInputKeyJustPressed(EKeys::P)) Shown.open(Menu::Page::Pause);

	const bool bDown = Player.IsInputKeyDown(EKeys::LeftMouseButton);
	Settling = FMath::Max(0.0f, Settling - Seconds);
	if (bWasOpen && !IsOpen()) bHeld = bDown, Settling = 0.15f;
	bHeld = bHeld && bDown;
	if (!bGiven.IsSet() || *bGiven != IsOpen()) GiveMouse(Player);
	if (!(Applied == Shown.settings())) Apply();
	ApplyImage();
	PlayMusic(Seconds);
	return Done;
}

Menu::Action UMenuDesk::ReadKeys(const APlayerController& Player)
{
	const auto Pressed = [&](std::initializer_list<FKey> Keys) {
		for (const FKey& Key : Keys)
			if (Player.WasInputKeyJustPressed(Key)) return true;
		return false;
	};
	if (Pressed({EKeys::Up, EKeys::W, EKeys::Z})) Shown.move(-1);
	if (Pressed({EKeys::Down, EKeys::S})) Shown.move(1);
	if (Pressed({EKeys::Left, EKeys::A, EKeys::Q})) Shown.change(-1);
	if (Pressed({EKeys::Right, EKeys::D})) Shown.change(1);
	if (Pressed({EKeys::Escape})) return Shown.back();
	if (Pressed({EKeys::Enter, EKeys::SpaceBar})) return Shown.press();

	FVector2D Screen(0, 0), Now(-1, -1);
	if (const UGameViewportClient* Window = GetWorld()->GetGameViewport()) Window->GetViewportSize(Screen);
	if (Screen.Y <= 0 || !Player.GetMousePosition(Now.X, Now.Y)) return Menu::Action::None;
	const bool bMoved = !Now.Equals(Mouse, 0.5);
	Mouse = Now;
	const int32 Line = FMenuView::LineAt(Mouse, Shown, Screen);
	if (!Player.IsInputKeyDown(EKeys::LeftMouseButton)) Sliding = -1;
	if (Sliding >= 0) Shown.slide_to(FMenuView::PartAt(Mouse, Sliding, Shown, Screen));
	else if (bMoved) Shown.choose(Line);
	if (Line < 0 || Shown.lines()[Line].locked || !Pressed({EKeys::LeftMouseButton})) return Menu::Action::None;
	Shown.choose(Line);
	if (Shown.lines()[Line].part)
	{
		// On the bar only: a click on the name only chooses the line.
		if (Mouse.X >= FMenuView::BarPlace(Line, Shown, Screen).Min.X - Screen.Y * 0.01) Shown.slide_to(FMenuView::PartAt(Mouse, Sliding = Line, Shown, Screen));
		return Menu::Action::None;
	}
	if (!Shown.lines()[Line].value.empty())
	{
		// The left arrow, or anywhere else for the next value.
		const FBox2D Bar = FMenuView::BarPlace(Line, Shown, Screen);
		Shown.change(Mouse.X > Bar.Min.X - Screen.Y * 0.05 && Mouse.X < Bar.GetCenter().X ? -1 : 1);
		return Menu::Action::None;
	}
	return Shown.press();
}

void UMenuDesk::GiveMouse(APlayerController& Player)
{
	bGiven = IsOpen();
	Player.SetShowMouseCursor(*bGiven);
	if (*bGiven)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Player.SetInputMode(Mode);
	}
	else
	{
		Player.SetInputMode(FInputModeGameOnly());
		// Take the mouse at once: the menu may have let it go, and without it the head does not turn.
		const UGameViewportClient* Window = GetWorld()->GetGameViewport();
		ULocalPlayer* Local = Player.GetLocalPlayer();
		if (Window && Local && Window->GetGameViewportWidget()) Local->GetSlateOperations().CaptureMouse(Window->GetGameViewportWidget().ToSharedRef());
	}
	Mouse = FVector2D(-1, -1);
	Sliding = -1;
}

void UMenuDesk::Apply()
{
	const Settings& Now = Shown.settings();
	if (Now.full_screen != Applied.full_screen)
	{
		FDisplayMetrics Display;
		FDisplayMetrics::RebuildDisplayMetrics(Display);
		if (Now.full_screen) FSystemResolution::RequestResolutionChange(Display.PrimaryDisplayWidth, Display.PrimaryDisplayHeight, EWindowMode::WindowedFullscreen);
		else FSystemResolution::RequestResolutionChange(WindowWidth, WindowHeight, EWindowMode::Windowed);
	}
	if (Now.image != Applied.image) ImageHeight = 0;
	Applied = Now;
	Now.save(TCHAR_TO_UTF8(*File()));
}

float UMenuDesk::ScreenPercentage(int32 Lines, double WindowHeightNow)
{
	return Lines <= 0 || WindowHeightNow <= 0 ? 100.0f : FMath::Clamp(static_cast<float>(100 * Lines / WindowHeightNow), 25.0f, 100.0f);
}

void UMenuDesk::ApplyImage()
{
	FVector2D Screen(0, 0);
	if (const UGameViewportClient* Window = GetWorld()->GetGameViewport()) Window->GetViewportSize(Screen);
	if (Screen.Y <= 0 || Screen.Y == ImageHeight) return;
	ImageHeight = Screen.Y;
	if (IConsoleVariable* Percentage = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
		Percentage->Set(ScreenPercentage(Settings::kImages[Shown.settings().image], Screen.Y), ECVF_SetByConsole);
}

void UMenuDesk::PlayMusic(float Seconds)
{
	const bool bWanted = Shown.page() == Menu::Page::Title || (Shown.page() == Menu::Page::Options && Shown.opened_from() == Menu::Page::Title);
	if (bWanted && !Music)
	{
		USoundWave* Sound = LoadObject<USoundWave>(nullptr, TEXT("/Game/Music/menu_1"));
		if (!Sound) return;
		Sound->bLooping = true;
		Music = UGameplayStatics::SpawnSound2D(this, Sound, 1, 1, 0, nullptr, false, false);
		if (!Music) return;
		Music->bIsUISound = true;
		Loudness = 1;
	}
	if (!Music) return;
	Loudness = FMath::Clamp(Loudness + (bWanted ? Seconds : -Seconds) / Fade, 0.0f, 1.0f);
	if (Loudness <= 0)
	{
		Music->DestroyComponent();
		Music = nullptr;
		return;
	}
	const float Chosen = static_cast<float>(Shown.settings().music) / Settings::kLoudest;
	Music->SetVolumeMultiplier(FMath::Max(Loudness * Chosen * Chosen, 0.0001f));  // never quite zero: it would stop
}
