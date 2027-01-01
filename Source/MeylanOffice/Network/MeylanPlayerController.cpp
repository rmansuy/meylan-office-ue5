#include "Network/MeylanPlayerController.h"

#include <utility>

#include "EngineUtils.h"
#include "Stage/MissionActor.h"
#include "Stage/OfficeActor.h"

namespace
{
constexpr std::size_t MostWaiting = 240;  // packets: when the game is stopped for a while, the last ones are enough
}

// The game mode starts the mission, but it is only on the computer that decides. The others do it here.
void AMeylanPlayerController::PlayerTick(float Seconds)
{
	Super::PlayerTick(Seconds);
	if (HasAuthority() || TActorIterator<AMissionActor>(GetWorld())) return;
	const TActorIterator<AOfficeActor> Office(GetWorld());
	if (Office && Office->HasActorBegunPlay()) GetWorld()->SpawnActor<AMissionActor>();
}

void AMeylanPlayerController::Send(const Archive::Bytes& Bytes)
{
	FPacket Packet;
	Packet.Bytes = Bytes;
	if (HasAuthority()) ClientHear(Packet);
	else ServerHear(Packet);
}

std::vector<Archive::Bytes> AMeylanPlayerController::Receive() { return std::exchange(Received, {}); }

void AMeylanPlayerController::ServerHear_Implementation(const FPacket& Packet) { Keep(Packet); }

void AMeylanPlayerController::ClientHear_Implementation(const FPacket& Packet) { Keep(Packet); }

void AMeylanPlayerController::Keep(const FPacket& Packet)
{
	if (Received.size() == MostWaiting) Received.erase(Received.begin());
	Received.push_back(Packet.Bytes);
}
