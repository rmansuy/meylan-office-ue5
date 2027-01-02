#pragma once

#include <memory>

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Stage/MouseCheck.h"
#include "Stage/ScreenTour.h"
#include "game/blood.h"
#include "game/daylight.h"
#include "game/debris.h"
#include "game/game.h"
#include "game/music_director.h"
#include "game/sound_director.h"

#include "MissionActor.generated.h"

class AOfficeActor;
class UBloodView;
class UCharacterView;
class UDebrisView;
class URideView;
class USkyView;
class UGrenadeView;
class UFloodView;
class UMenuDesk;
class UNetworkLink;
class UMusicBox;
class UPartsView;
class USoundBox;

// Runs the menu and the rules of the game, then shows and plays what they say.
UCLASS()
class AMissionActor : public AActor
{
	GENERATED_BODY()

public:
	AMissionActor();
	virtual ~AMissionActor() override;

	virtual void BeginPlay() override;
	virtual void Tick(float Seconds) override;

	const UMenuDesk* GetDesk() const { return Desk; }
	const Ride& GetRide() const { return Tour.GetRide() < 0 && Rules ? Rules->ride() : Shown; }  // the end, when it is won
	const Game* GetGame() const { return Rules.get(); }
	FString GetWords() const;  // what is being said
	const Spectator* GetWatching() const { return bWatches ? &Watching : nullptr; }  // the host who does not play
	FString GetNews() const;   // of the other computers

private:
	void RunMenu(APlayerController& Player, float Seconds);
	void Watch(const Spectator::Orders& Orders, float Seconds);  // as the host who does not play
	const Player* Seer() const;  // whose eyes the picture is taken from; nobody: nullptr
	Camera Look() const;  // where the picture is taken from
	void ShowPeople(float Seconds);
	void ShowLolo(const Mission& Story, float Seconds);
	void ShowPlayers(float Seconds);  // the other ones
	void ShowVehicles();
	void ShowGrenades(float Seconds);
	void ShowAxes();
	void PlaySounds(float Seconds);

	UPROPERTY(Transient)
	TObjectPtr<AOfficeActor> Office;
	UPROPERTY(Transient)
	TObjectPtr<UCharacterView> LoloView;
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UCharacterView>> PlayerViews;  // of the others, by their number
	Mode Dressed = Mode::Mission;  // how they are
	int32 DressedRoro = -1;         // and who is in orange
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UCharacterView>> HackerViews;  // by the number of the hacker
	UPROPERTY()
	TObjectPtr<UPartsView> Truck;
	UPROPERTY()
	TObjectPtr<UPartsView> Helicopter;
	UPROPERTY()
	TObjectPtr<UPartsView> Parachute;
	UPROPERTY()
	TObjectPtr<UPartsView> Axes;  // that nobody has taken

	UPROPERTY()
	TObjectPtr<UPartsView> Items;  // the pickups
	UPROPERTY()
	TObjectPtr<UDebrisView> DebrisMeshes;
	UPROPERTY()
	TObjectPtr<UGrenadeView> Thrown;
	UPROPERTY()
	TObjectPtr<USkyView> Sky;
	UPROPERTY()
	TObjectPtr<URideView> Leaving;
	UPROPERTY()
	TObjectPtr<UPartsView> Birds;  // and the people under paragliders
	UPROPERTY()
	TObjectPtr<UBloodView> Stains;
	UPROPERTY()
	TObjectPtr<UFloodView> Water;  // of the toilets
	UPROPERTY(Transient)
	TObjectPtr<USoundBox> Sounds;
	UPROPERTY(Transient)
	TObjectPtr<UMusicBox> Music;  // of the fights

	UPROPERTY(Transient)
	TObjectPtr<UMenuDesk> Desk;  // none during a tour
	UPROPERTY(Transient)
	TObjectPtr<UNetworkLink> Link;

	std::unique_ptr<Game> Rules;
	SoundDirector Director;
	MusicDirector Conductor;
	Spectator Watching;
	bool bWatches = false;
	Debris Flying;
	Blood Spilt;
	Daylight Day;
	FScreenTour Tour;
	FMouseCheck MouseCheck;
	Ride Shown;  // during a tour
	float SkyTime = 0;
	float TitleTime = 0;  // seconds since the first screen came
};
