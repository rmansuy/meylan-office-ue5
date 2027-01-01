#include "Stage/MenuDesk.h"

#include "Components/AudioComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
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
constexpr float Settle = 0.15f;   // seconds: the pointer jumps when it is hidden
constexpr float TakeAgain = 0.25f;  // seconds between two tries
constexpr float Fade = 1.5f;  // seconds for the music to come or go
constexpr int32 WindowWidth = 1600, WindowHeight = 900;  // when it is not the full screen
}

FString UMenuDesk::File() { return FPaths::ProjectSavedDir() / TEXT("settings.txt"); }

void UMenuDesk::Start(Menu::Page First, Menu::Role Role)
{
	Shown = Menu(Settings::load(TCHAR_TO_UTF8(*File())));
	Shown.open(First);
	Shown.set_role(Role);
	if (Shown.settings().full_screen) Apply();
	Applied = Shown.settings();
}

Menu::Action UMenuDesk::Tick(APlayerController& Player, float Seconds)
{
	const bool bWasOpen = IsOpen();
	Menu::Action Done = Menu::Action::None;
	if (IsOpen()) Done = ReadKeys(Player);
	else if (Player.WasInputKeyJustPressed(EKeys::Escape) || Player.WasInputKeyJustPressed(EKeys::P)) Shown.open(Menu::Page::Pause);

#if PLATFORM_MAC
	// macOS may show the window without giving it the keys, which then go to another application.
	if (bWasOpen && (!IsOpen() || Done != Menu::Action::None) && !FPlatformApplicationMisc::IsThisApplicationForeground()) FPlatformApplicationMisc::ActivateApplication();
#endif

	const bool bDown = Player.IsInputKeyDown(EKeys::LeftMouseButton);
	Settling = FMath::Max(0.0f, Settling - Seconds);
	if (bWasOpen && !IsOpen()) bHeld = bDown, Settling = Settle;
	bHeld = bHeld && bDown;
	if (!bGiven.IsSet() || *bGiven != IsOpen()) GiveMouse(Player);
	else KeepMouse(Player, Seconds);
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
	if (Shown.page() == Menu::Page::Multiplayer) TypeAddress(Player);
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
	if (Shown.lines()[Line].kind == Menu::Line::Kind::Address) return Menu::Action::None;
	if (!Shown.lines()[Line].value.empty())
	{
		// The left arrow, or anywhere else for the next value.
		const FBox2D Bar = FMenuView::BarPlace(Line, Shown, Screen);
		Shown.change(Mouse.X > Bar.Min.X - Screen.Y * 0.05 && Mouse.X < Bar.GetCenter().X ? -1 : 1);
		return Menu::Action::None;
	}
	return Shown.press();
}

// The digits of a QWERTY keyboard, the same keys of an AZERTY one, or what was copied.
void UMenuDesk::TypeAddress(const APlayerController& Player)
{
	static const TMap<FKey, char> Letters = {
		{EKeys::Zero, '0'}, {EKeys::One, '1'}, {EKeys::Two, '2'}, {EKeys::Three, '3'}, {EKeys::Four, '4'}, {EKeys::Five, '5'}, {EKeys::Six, '6'}, {EKeys::Seven, '7'}, {EKeys::Eight, '8'}, {EKeys::Nine, '9'},
		{EKeys::NumPadZero, '0'}, {EKeys::NumPadOne, '1'}, {EKeys::NumPadTwo, '2'}, {EKeys::NumPadThree, '3'}, {EKeys::NumPadFour, '4'}, {EKeys::NumPadFive, '5'}, {EKeys::NumPadSix, '6'}, {EKeys::NumPadSeven, '7'}, {EKeys::NumPadEight, '8'}, {EKeys::NumPadNine, '9'},
		{EKeys::A_AccentGrave, '0'}, {EKeys::Ampersand, '1'}, {EKeys::E_AccentAigu, '2'}, {EKeys::Quote, '3'}, {EKeys::Apostrophe, '4'}, {EKeys::LeftParantheses, '5'}, {EKeys::Hyphen, '6'}, {EKeys::E_AccentGrave, '7'}, {EKeys::Underscore, '8'}, {EKeys::C_Cedille, '9'},
		{EKeys::Period, '.'}, {EKeys::Semicolon, '.'}, {EKeys::Decimal, '.'}, {EKeys::Colon, ':'}};
	for (const auto& [Key, Letter] : Letters)
		if (Player.WasInputKeyJustPressed(Key)) Shown.type(Letter);
	if (Player.WasInputKeyJustPressed(EKeys::BackSpace)) Shown.erase();
	const bool bCommand = Player.IsInputKeyDown(EKeys::LeftCommand) || Player.IsInputKeyDown(EKeys::RightCommand) || Player.IsInputKeyDown(EKeys::LeftControl) || Player.IsInputKeyDown(EKeys::RightControl);
	if (!bCommand || !Player.WasInputKeyJustPressed(EKeys::V)) return;
	FString Copied;
	FPlatformApplicationMisc::ClipboardPaste(Copied);
	while (!Shown.settings().address.empty()) Shown.erase();
	for (const TCHAR Letter : Copied.Left(64)) Shown.type(Letter < 128 ? static_cast<char>(Letter) : ' ');
}

void UMenuDesk::KeepMouse(APlayerController& Player, float Seconds)
{
	SinceTaken += Seconds;
	const UGameViewportClient* Window = GetWorld()->GetGameViewport();
	const TSharedPtr<SViewport> Widget = Window ? Window->GetGameViewportWidget() : nullptr;
	if (!Widget || SinceTaken < TakeAgain || !IsLost(IsOpen(), FPlatformApplicationMisc::IsThisApplicationForeground(), Widget->HasAnyUserFocus().IsSet(), Widget->HasMouseCapture())) return;
	GiveMouse(Player);
	Settling = Settle;
}

void UMenuDesk::GiveMouse(APlayerController& Player)
{
	SinceTaken = 0;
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

bool UMenuDesk::IsTitle() const
{
	const Menu::Page Page = Shown.page();
	return Page == Menu::Page::Title || Page == Menu::Page::Multiplayer || (Page == Menu::Page::Options && Shown.opened_from() == Menu::Page::Title);
}

void UMenuDesk::PlayMusic(float Seconds)
{
	const bool bWanted = IsTitle();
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
