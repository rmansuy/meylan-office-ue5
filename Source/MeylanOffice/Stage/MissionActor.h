#pragma once

#include <memory>

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Stage/ScreenTour.h"
#include "game/game.h"
#include "game/sound_director.h"

#include "MissionActor.generated.h"

class AOfficeActor;
class UCharacterView;
class UInstancedStaticMeshComponent;
class UPartsView;
class USoundBox;

// Runs the rules of the game, then shows and plays what they say.
UCLASS()
class AMissionActor : public AActor
{
	GENERATED_BODY()

public:
	AMissionActor();
	virtual ~AMissionActor() override;

	virtual void BeginPlay() override;
	virtual void Tick(float Seconds) override;

	const Game* GetGame() const { return Rules.get(); }
	FString GetWords() const;  // what is being said

private:
	void ShowPeople(float Seconds);
	void ShowVehicles();
	void ShowImpacts();
	void PlaySounds(float Seconds);

	UPROPERTY(Transient)
	TObjectPtr<AOfficeActor> Office;
	UPROPERTY(Transient)
	TObjectPtr<UCharacterView> LoloView;
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UCharacterView>> HackerViews;  // by the number of the hacker
	UPROPERTY()
	TObjectPtr<UPartsView> Truck;
	UPROPERTY()
	TObjectPtr<UPartsView> Helicopter;
	UPROPERTY()
	TObjectPtr<UPartsView> Parachute;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Impacts;
	UPROPERTY(Transient)
	TObjectPtr<USoundBox> Sounds;

	std::unique_ptr<Game> Rules;
	SoundDirector Director;
	FScreenTour Tour;
	FVector LastImpact = FVector::ZeroVector;
};
