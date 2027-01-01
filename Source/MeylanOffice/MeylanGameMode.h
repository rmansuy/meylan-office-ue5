#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "MeylanGameMode.generated.h"

// Says who plays, and starts the mission in the office of the level.
UCLASS()
class AMeylanGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMeylanGameMode();

	virtual void BeginPlay() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
};
