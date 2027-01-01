#include "Network/NetworkLink.h"

#include <stdexcept>

#include "Engine/World.h"
#include "EngineUtils.h"
#include "IPAddress.h"
#include "MeylanOffice.h"
#include "Network/MeylanPlayerController.h"
#include "SocketSubsystem.h"

void UNetworkLink::Start(Game& Rules)
{
	const ENetMode Mode = GetWorld()->GetNetMode();
	if (Mode == NM_ListenServer) Deciding = std::make_unique<Host>(Rules);
	if (Mode == NM_Client) Visiting = std::make_unique<Guest>(Rules);
	if (Deciding) Address = GetAddress();
}

void UNetworkLink::Play(const Controls& Mine, float Seconds)
{
	if (Deciding) Host_Play(Mine, Seconds);
	if (Visiting) Guest_Play(Mine, Seconds);
}

void UNetworkLink::Host_Play(const Controls& Mine, float Seconds)
{
	for (auto It = Numbers.CreateIterator(); It; ++It)
	{
		if (It.Key().IsValid()) continue;
		UE_LOG(LogMeylan, Log, TEXT("Player %d has left"), It.Value() + 1);
		Deciding->leave(It.Value());
		It.RemoveCurrent();
	}
	for (AMeylanPlayerController* Player : TActorRange<AMeylanPlayerController>(GetWorld()))
	{
		if (Player->IsLocalController()) continue;
		int32* Number = Numbers.Find(Player);
		if (!Number)
		{
			try
			{
				Number = &Numbers.Add(Player, Deciding->join());
				UE_LOG(LogMeylan, Log, TEXT("Player %d has joined"), *Number + 1);
			}
			catch (const std::runtime_error&)
			{
				continue;  // no room; the game mode has already told them
			}
		}
		for (const Archive::Bytes& Packet : Player->Receive()) Deciding->hear(*Number, Packet);
	}
	Deciding->play(Mine, Seconds);
	for (const auto& [Player, Number] : Numbers)
		if (const auto Found = Deciding->packets().find(Number); Found != Deciding->packets().end()) Player->Send(Found->second);
}

void UNetworkLink::Guest_Play(const Controls& Mine, float Seconds)
{
	AMeylanPlayerController* Player = Cast<AMeylanPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Player) return;
	for (Archive::Bytes& Packet : Player->Receive()) Visiting->hear(MoveTemp(Packet));
	Visiting->play(Mine, Seconds);
	Player->Send(Visiting->packet());
}

FString UNetworkLink::GetNews() const
{
	if (Deciding && Numbers.IsEmpty()) return TEXT("YOUR FRIENDS CAN JOIN:  ") + Address;
	if (!Visiting) return FString();
	switch (Visiting->state())
	{
		case Guest::State::Waiting: return TEXT("JOINING THE GAME...");
		case Guest::State::Silent: return TEXT("THE OTHER COMPUTER DOES NOT ANSWER...");
		case Guest::State::OtherVersion: return TEXT("THE OTHER COMPUTER HAS ANOTHER VERSION OF THE GAME");
		default: return FString();
	}
}

FString UNetworkLink::GetAddress()
{
	bool bAny = false;
	const TSharedRef<FInternetAddr> Found = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, bAny);
	return Found->IsValid() ? Found->ToString(false) : TEXT("?");
}
