#include "Stage/MouseCheck.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
#include "MeylanOffice.h"
#include "Stage/MenuDesk.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "game/game.h"

namespace
{
constexpr float Opening = 2;    // seconds for the window to come
constexpr float TakesBack = 0.7f;  // seconds the game has to take the keys and the mouse again
constexpr float Tries = 0.5f;     // seconds to press the key and move the mouse
}

FMouseCheck::FMouseCheck() : bOn(FParse::Param(FCommandLine::Get(), TEXT("MeylanMouseCheck")))
{
	const auto Tap = [](const FKey& Key) { Press(Key, true), Press(Key, false); };
	Steps = {
		{TEXT("after PLAY"), [=] { Tap(EKeys::Enter); }},
		{TEXT("after the mouse is let go"), [] { FSlateApplication::Get().ReleaseAllPointerCapture(); }},
		{TEXT("after the keys go elsewhere"), [] { FSlateApplication::Get().ClearKeyboardFocus(); }},
		{TEXT("after both"), [] { FSlateApplication::Get().ReleaseAllPointerCapture(), FSlateApplication::Get().ClearKeyboardFocus(); }},
		{TEXT("after another window"), [] { ActivateWindow(false), ActivateWindow(true); }},
		{TEXT("after another application"), [] {
			ActivateWindow(false);
			FSlateApplication::Get().OnApplicationActivationChanged(false);
			FSlateApplication::Get().OnApplicationActivationChanged(true);
			ActivateWindow(true);
		}},
		{TEXT("in the pause"), [=] { Tap(EKeys::Escape); }},
		{TEXT("after the pause"), [=] { Tap(EKeys::Enter); }},
	};
}

void FMouseCheck::Press(const FKey& Key, bool bDown)
{
	const FKeyEvent Event(Key, FModifierKeysState(), FSlateApplication::Get().GetUserIndexForKeyboard(), false, 0, 0);
	if (bDown) FSlateApplication::Get().ProcessKeyDownEvent(Event);
	else FSlateApplication::Get().ProcessKeyUpEvent(Event);
}

void FMouseCheck::ActivateWindow(bool bActive)
{
	const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	if (Window) FSlateApplication::Get().OnWindowActivationChanged(Window->GetNativeWindow().ToSharedRef(), bActive ? EWindowActivation::ActivateByMouse : EWindowActivation::Deactivate);
}

void FMouseCheck::Tick(const APlayerController& Player, const UMenuDesk& Desk, const Game& Rules, float Seconds)
{
	if (!bOn) return;
	Time += Seconds;
	if (Number < 0 ? Time < Opening : Time < TakesBack) return;
	if (Number >= 0 && Time < TakesBack + Tries)
	{
		if (!bKeys && Time < TakesBack + Seconds) Yaw = Rules.camera().yaw;
		Press(EKeys::W, true);
		FSlateApplication::Get().OnRawMouseMove(20, 0);
		bKeys = bKeys || Player.IsInputKeyDown(EKeys::W);
		bTurned = bTurned || FMath::Abs(Rules.camera().yaw - Yaw) > 0.05f;
		return;
	}
	if (Number >= 0 && !bJudged)
	{
		bJudged = true;
		Press(EKeys::W, false);
		// In the pause the keys are for the menu, and the player must not move.
		const TSharedPtr<SViewport> Window = GEngine->GameViewport->GetGameViewportWidget();
		const bool bMenu = Desk.IsOpen(), bHeld = Window && Window->HasMouseCapture(), bFront = FPlatformApplicationMisc::IsThisApplicationForeground();
		const bool bGood = Steps[Number].Name == FString(TEXT("in the pause")) ? bMenu && !bTurned : !bMenu && bKeys && bTurned && bHeld && bFront;  // behind, the real keys go to another application
		if (!bGood) ++Failed;
		UE_LOG(LogMeylan, Display, TEXT("Mouse check: %s %s (menu %d, key %d, turned %d, mouse held %d, in front %d)"), *FString(Steps[Number].Name), bGood ? TEXT("good") : TEXT("FAILED"),
			bMenu, bKeys, bTurned, bHeld, bFront);
	}
	// The pointer may be over another line of the menu: back to the first one, PLAY or RESUME, before Enter.
	if (Desk.IsOpen() && Desk.GetMenu().chosen() != 0) return Press(EKeys::Up, true), Press(EKeys::Up, false);
	bKeys = bTurned = bJudged = false;
	Time = 0;
	if (++Number < Steps.Num()) return Steps[Number].Do();
	UE_LOG(LogMeylan, Display, TEXT("Mouse check: %s"), Failed == 0 ? TEXT("all good") : TEXT("FAILED"));
	bOn = false;
	FPlatformMisc::RequestExit(false);
}
