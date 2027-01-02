#pragma once

#include "CoreMinimal.h"
#include "game/spectator.h"

class UCanvas;

// What the host who does not play has on the screen: how the game goes, and a table of all the players.
class FSupervisionView
{
public:
	static void Draw(UCanvas& Canvas, const Game& Now, const Spectator& Watching);

	// In one line: the wave, the time, who wins.
	static FString GetNews(const Game& Now);
	static FString GetState(const Game& Now, int32 Player);  // empty: nothing special
};
