#include "MeylanGameMode.h"

#include "Engine/World.h"
#include "Network/MeylanPlayerController.h"
#include "Stage/MissionActor.h"
#include "Stage/MissionHud.h"
#include "Stage/PlayerPawn.h"

AMeylanGameMode::AMeylanGameMode()
{
	DefaultPawnClass = APlayerPawn::StaticClass();
	HUDClass = AMissionHud::StaticClass();
	PlayerControllerClass = AMeylanPlayerController::StaticClass();
}

void AMeylanGameMode::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->SpawnActor<AMissionActor>();
}

// The players who are already here, with the one of this computer.
void AMeylanGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (GetNumPlayers() >= static_cast<int32>(Game::kMostPlayers)) ErrorMessage = TEXT("FULL");
}
