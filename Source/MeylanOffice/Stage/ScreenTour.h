#pragma once

#include "CoreMinimal.h"
#include "core/camera.h"
#include "game/game.h"
#include "game/menu.h"
#include "game/spectator.h"

// To check the game without playing: goes from one view to the next, measures how fast each one is
// drawn, takes a picture of it in Saved/Tour, then leaves. From the command line:
//   -MeylanTour="player;lolo;hacker;truck;x y z yaw pitch"   metres of the rules, angles in degrees
//   -MeylanAdvance=20   plays that many seconds before the first picture, without the player
//   -MeylanFreeze       then stops the time
//   -MeylanNight=0.8    at this time, from 0, the afternoon, to 1, the middle of the night
//   -MeylanRide=6       the end of a game that is won, that many seconds after the motorbike is seen
//   -MeylanPlayers=3    that many players, who only stand there but the first one
//   -MeylanDeathmatch   everyone against everyone
//   -MeylanHunt         the first player is Lolo, against the hackers
//   -MeylanRoro         the same, and the second one is Roro
//   -MeylanMe=1         which player it is seen from, from 0
//   -MeylanWatch=eyes   as the host who only watches: eyes, behind or free
//   -MeylanMenu=title   with this page of the menu: title, multiplayer, pause or options
class FScreenTour
{
public:
	FScreenTour();

	bool IsOn() const { return !Views.IsEmpty(); }
	bool IsFrozen() const { return bFrozen; }
	float GetAdvance() const { return Advance; }
	float GetNight() const { return Night; }  // less than 0: the one of the game
	float GetRide() const { return Ride; }  // seconds; less than 0: the game goes on
	Mode GetMode() const { return Played; }
	int32 GetPlayers() const { return Players; }
	int32 GetMe() const { return Me; }
	TOptional<Spectator::View> GetWatch() const { return Watch; }
	Menu::Page GetMenu() const { return Page; }
	bool ShowsPlayer() const { return !IsOn() || Current() == TEXT("player"); }

	Camera Look(const Game& Rules) const;
	void Tick(float Seconds);

private:
	const FString& Current() const { return Views[FMath::Min(Number, Views.Num() - 1)]; }

	TArray<FString> Views;
	float Advance = 0;
	bool bFrozen = false;
	float Night = -1;
	float Ride = -1;
	Menu::Page Page = Menu::Page::Closed;
	Mode Played = Mode::Mission;
	int32 Players = 1;
	int32 Me = 0;
	TOptional<Spectator::View> Watch;
	int32 Number = 0;
	int32 Frames = 0;
	TArray<float> Times;     // milliseconds, from one picture to the next
	TArray<float> GpuTimes;  // of the graphics card alone: the screen does not hold it back
};
