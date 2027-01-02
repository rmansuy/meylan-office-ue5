#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "game/game.h"
#include "game/spectator.h"

#include "PlayerPawn.generated.h"

class UCameraComponent;
class USurfaceLibrary;
class UWeaponView;

// The eyes and the hands of the player. What the player does is decided by the rules.
UCLASS()
class APlayerPawn : public APawn
{
	GENERATED_BODY()

public:
	APlayerPawn();
	virtual void Tick(float Seconds) override;

	Controls ReadControls(bool bOver) const;  // bOver: the game is, R starts another one
	Spectator::Orders ReadOrders() const;  // of the host who only watches
	void Show(const Game& Now, const Camera& Eyes, bool bWeapon, USurfaceLibrary& Surfaces);

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> View;
	UPROPERTY()
	TObjectPtr<UWeaponView> Weapon;
};
