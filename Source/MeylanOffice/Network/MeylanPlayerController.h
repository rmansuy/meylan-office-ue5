#pragma once

#include <vector>

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Network/Packet.h"

#include "MeylanPlayerController.generated.h"

// One for each player. Between two computers, it carries the packets of the rules both ways; any of them may be lost.
UCLASS()
class AMeylanPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void PlayerTick(float Seconds) override;

	void Send(const Archive::Bytes& Packet);  // to the other computer
	std::vector<Archive::Bytes> Receive();    // what has come from it since the last time

private:
	UFUNCTION(Server, Unreliable)
	void ServerHear(const FPacket& Packet);
	UFUNCTION(Client, Unreliable)
	void ClientHear(const FPacket& Packet);
	void Keep(const FPacket& Packet);

	std::vector<Archive::Bytes> Received;
};
