#include "MeylanGameMode.h"

#include "Engine/World.h"
#include "Stage/MissionActor.h"
#include "Stage/MissionHud.h"
#include "Stage/PlayerPawn.h"

AMeylanGameMode::AMeylanGameMode()
{
	DefaultPawnClass = APlayerPawn::StaticClass();
	HUDClass = AMissionHud::StaticClass();
}

void AMeylanGameMode::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->SpawnActor<AMissionActor>();
}
