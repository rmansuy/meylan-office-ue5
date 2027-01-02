#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "game/mode.h"

#include "NetworkNews.generated.h"

class UNetDriver;

// Opens a game for the others or goes into one, and remembers why it did not work: the level changes meanwhile.
UCLASS()
class UNetworkNews : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void Host(const UObject& World, Mode Played, bool bOnlyWatches);
	static Mode GetMode(const UWorld& World);  // the one it was opened for
	static bool OnlyWatches(const UWorld& World);  // the host does not play
	void Join(APlayerController& Player, const FString& Address);
	void Leave(const UObject& World);  // back to the first screen

	void Watch(UWorld& World);  // gives up when nobody answers

	const FString& GetMessage() const { return Message; }  // for the first screen

private:
	void OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Failure, const FString& Why);
	void OnTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Why);

	FString Message;
	double Asked = 0;  // when Join() was called, in seconds
	FDelegateHandle NetworkHandle, TravelHandle;
};
