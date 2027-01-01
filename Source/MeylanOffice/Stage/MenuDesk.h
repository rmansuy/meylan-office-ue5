#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "game/menu.h"

#include "MenuDesk.generated.h"

class APlayerController;
class UAudioComponent;

// Runs the menu: its keys and its mouse, its music, and what the options change in the window.
UCLASS()
class UMenuDesk : public UObject
{
	GENERATED_BODY()

public:
	void Start(Menu::Page First, Menu::Role Role = Menu::Role::Alone);  // the page the game begins with
	Menu::Action Tick(APlayerController& Player, float Seconds);

	const Menu& GetMenu() const { return Shown; }
	bool IsTitle() const;  // the first screen, or a page opened from it
	bool IsOpen() const { return Shown.is_open(); }
	bool TakesClicks() const { return IsOpen() || bHeld; }  // the click that closed the menu does not shoot
	bool TakesMoves() const { return IsOpen() || Settling > 0; }  // nor does it turn the head: the pointer jumps when it is hidden

	// How much of the window is drawn, in percents, to have this many lines; 0 lines for all.
	static float ScreenPercentage(int32 Lines, double WindowHeight);
	// Whether the game lost the keys or the mouse while it is played, and can take them: another application may be in front.
	static bool IsLost(bool bMenu, bool bFront, bool bKeys, bool bMouse) { return !bMenu && bFront && !(bKeys && bMouse); }

private:
	Menu::Action ReadKeys(const APlayerController& Player);
	void TypeAddress(const APlayerController& Player);
	void GiveMouse(APlayerController& Player);  // to the menu, or back to the game
	void KeepMouse(APlayerController& Player, float Seconds);  // in the game: the window lets it go when it comes in front
	void Apply();
	void ApplyImage();
	void PlayMusic(float Seconds);
	static FString File();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;

	Menu Shown;
	Settings Applied;
	TOptional<bool> bGiven;       // the mouse is with the menu
	bool bHeld = false;           // the button is still down since the menu closed
	float SinceTaken = 0;         // seconds since the game took the mouse
	float Settling = 0;           // seconds before the mouse turns the head again
	int32 Sliding = -1;           // the line whose bar the mouse holds
	FVector2D Mouse{-1, -1};      // where it was
	double ImageHeight = 0;       // of the window, when the image was last set
	float Loudness = 0;
};
