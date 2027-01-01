#pragma once

#include <memory>

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "game/guest.h"
#include "game/host.h"

#include "NetworkLink.generated.h"

class AMeylanPlayerController;

// Plays the game with the other computers: as the one that decides, or as a guest.
UCLASS()
class UNetworkLink : public UObject
{
	GENERATED_BODY()

public:
	void Start(Game& Rules);  // alone when the level was opened for one player

	bool IsOn() const { return Deciding || Visiting; }
	bool IsGuest() const { return Visiting != nullptr; }
	void Play(const Controls& Mine, float Seconds);
	FString GetNews() const;  // what the player must know about the other computers

	static FString GetAddress();  // of this computer, for the ones who want to join

private:
	void Host_Play(const Controls& Mine, float Seconds);
	void Guest_Play(const Controls& Mine, float Seconds);

	std::unique_ptr<Host> Deciding;
	std::unique_ptr<Guest> Visiting;
	TMap<TWeakObjectPtr<AMeylanPlayerController>, int32> Numbers;  // of the guests
	FString Address;
};
