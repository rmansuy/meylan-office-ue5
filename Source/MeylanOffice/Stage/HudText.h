#pragma once

#include "CoreMinimal.h"

class UCanvas;

// Words on the screen, in the letters of the game.
class FHudText
{
public:
	enum class ESide { Middle, Left, Right };  // which part of the words is at Place

	// Size: of a capital letter, as a part of half the height of the screen.
	static void Draw(UCanvas& Canvas, const FString& Text, FVector2D Place, float Size, FLinearColor Color, ESide Side = ESide::Middle);
};
