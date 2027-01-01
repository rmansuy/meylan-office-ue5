#pragma once

#include "CoreMinimal.h"
#include "game/menu.h"

class UCanvas;

// Draws the menu, and tells which line the mouse is on.
class FMenuView
{
public:
	static void Draw(UCanvas& Canvas, const Menu& Shown, const FString& News = FString());  // News: of the other computers

	static FBox2D LinePlace(int32 Line, const Menu& Shown, FVector2D Screen);
	static FBox2D BarPlace(int32 Line, const Menu& Shown, FVector2D Screen);
	static int32 LineAt(FVector2D Mouse, const Menu& Shown, FVector2D Screen);  // -1: none
	static float PartAt(FVector2D Mouse, int32 Line, const Menu& Shown, FVector2D Screen);  // of the bar, from 0 to 1

private:
	static void DrawTitle(UCanvas& Canvas);
	static void DrawLocked(UCanvas& Canvas, const FString& Why, FVector2D Left);
};
