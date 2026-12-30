#pragma once

#include "CoreMinimal.h"
#include "core/camera.h"
#include "game/game.h"
#include "game/menu.h"

// To check the game without playing: goes from one view to the next, measures how fast each one is
// drawn, takes a picture of it in Saved/Tour, then leaves. From the command line:
//   -MeylanTour="player;lolo;hacker;truck;x y z yaw pitch"   metres of the rules, angles in degrees
//   -MeylanAdvance=20   plays that many seconds before the first picture, without the player
//   -MeylanFreeze       then stops the time
//   -MeylanMenu=title   with this page of the menu: title, pause or options
class FScreenTour
{
public:
	FScreenTour();

	bool IsOn() const { return !Views.IsEmpty(); }
	bool IsFrozen() const { return bFrozen; }
	float GetAdvance() const { return Advance; }
	Menu::Page GetMenu() const { return Page; }
	bool ShowsPlayer() const { return !IsOn() || Current() == TEXT("player"); }

	Camera Look(const Game& Rules) const;
	void Tick(float Seconds);

private:
	const FString& Current() const { return Views[FMath::Min(Number, Views.Num() - 1)]; }

	TArray<FString> Views;
	float Advance = 0;
	bool bFrozen = false;
	Menu::Page Page = Menu::Page::Closed;
	int32 Number = 0;
	int32 Frames = 0;
	TArray<float> Times;     // milliseconds, from one picture to the next
	TArray<float> GpuTimes;  // of the graphics card alone: the screen does not hold it back
};
