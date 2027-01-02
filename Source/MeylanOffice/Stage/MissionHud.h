#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "game/game.h"
#include "game/spectator.h"

#include "MissionHud.generated.h"

// The crosshair and the messages of the mission: the wave, Lolo's situation, the end.
UCLASS()
class AMissionHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	// Where to draw a marker, from -1 to 1 to the right and upwards. Seen: from the eyes, ahead, to
	// the right and up. Aspect: width of the screen for a height of 1.
	static FVector2D MarkerPlace(const FVector& Seen, double Aspect);

	// Where a shot came from: 0 ahead, then clockwise, in radians.
	static double WoundAngle(const Camera& Eyes, Vec3 From);

	// In lines of at most Longest letters, cut between two words.
	static TArray<FString> Wrap(const FString& Text, int32 Longest);

private:
	// Height and Size are parts of half the screen, from its middle, upwards.
	void DrawLine(const FString& Text, float Height, float Size, FLinearColor Color);
	void DrawTextAt(const FString& Text, FVector2D Place, float Size, FLinearColor Color);
	void DrawMarker(const FString& Text, Vec3 Place, float Size, FLinearColor Color);
	void DrawWords(const FString& Words);  // what is being said, at the bottom
	void DrawDark(float Dark);  // over the whole screen
	void DrawBoss(const Hacker& Boss);
	void DrawHealth(const Health& Now);
	void DrawPickup(const Game& Now);  // the name of the one the player looks at, or what it gave
	void DrawWound(const Health& Now, const Camera& Eyes);  // red edges, and where the shot came from
	void DrawWeapon(const Arsenal& Weapons);  // what is in the hands, and what is left in it
	void DrawGrenades(const Grenades& Now);
	void DrawPlayers(const Game& Now);  // where the other ones are
	void DrawMatch(const Game& Now, const Deathmatch& Match);  // everyone against everyone
	void DrawHunt(const Game& Now, const Hunt& Chase);  // one of them is Lolo
	void DrawFriend(const Game& Now, const Hunt& Chase);           // Roro, for Lolo
	bool DrawRoro(const Game& Now, const Hunt& Chase, int32 Me);  // false: they do not play yet
	void DrawHuntEnd(const Hunt& Chase, int32 Me);
	void DrawGauge(float Part, float Height, FLinearColor Color);  // under a message
	void DrawKills(const Deathmatch& Match, int32 Me);
	void DrawScores(const Deathmatch& Match, int32 Me, float Top);  // of everyone, the best first
	void DrawSupervision(const Game& Now, const Spectator& Watching, const FString& News);  // for the host who does not play
	void DrawPlayed(const Game& Now);  // what the player has: weapon, health...
	void DrawMessages(const Game& Now, const Mission& Story);
};
