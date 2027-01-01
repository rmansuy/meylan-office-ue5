#pragma once

#include "CoreMinimal.h"

class APlayerController;
class Game;
class UMenuDesk;

// A test in the real game, with its window: -MeylanMouseCheck presses PLAY, takes the keys and the mouse away from the game in
// every way that was seen, and checks each time that a key and the mouse move the player again. It writes the result, then
// leaves. Run by tools/test.sh window.
class FMouseCheck
{
public:
	FMouseCheck();

	bool IsOn() const { return bOn; }
	void Tick(const APlayerController& Player, const UMenuDesk& Desk, const Game& Rules, float Seconds);

private:
	struct FStep
	{
		const TCHAR* Name;
		TFunction<void()> Do;
	};

	static void Press(const FKey& Key, bool bDown);
	static void ActivateWindow(bool bActive);

	TArray<FStep> Steps;
	bool bOn = false;
	int32 Number = -1;    // of the step
	float Time = 0;       // in this step, in seconds
	float Yaw = 0;        // of the player, before the mouse moved
	bool bKeys = false, bTurned = false, bJudged = false;
	int32 Failed = 0;
};
