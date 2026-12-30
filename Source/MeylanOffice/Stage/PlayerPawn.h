#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "game/game.h"

#include "PlayerPawn.generated.h"

class UCameraComponent;
class UPartsView;
class UPointLightComponent;
class USurfaceLibrary;

// The eyes and the hands of the player. What the player does is decided by the rules.
UCLASS()
class APlayerPawn : public APawn
{
	GENERATED_BODY()

public:
	APlayerPawn();

	Controls ReadControls() const;
	void Show(const Game& Now, const Camera& Eyes, bool bWeapon, USurfaceLibrary& Surfaces);

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> View;
	UPROPERTY()
	TObjectPtr<UPartsView> Weapon;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Flash;
};
