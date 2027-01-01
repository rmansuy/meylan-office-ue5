#include "Network/NetworkNews.h"

#include "Engine/Engine.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "MeylanOffice.h"

namespace
{
const FName Map(TEXT("/Game/Maps/Meylan"));
constexpr float Patience = 12;  // seconds
const TCHAR* const Deathmatch = TEXT("deathmatch");  // in the address of the level
}

void UNetworkNews::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	NetworkHandle = GEngine->OnNetworkFailure().AddUObject(this, &UNetworkNews::OnNetworkFailure);
	TravelHandle = GEngine->OnTravelFailure().AddUObject(this, &UNetworkNews::OnTravelFailure);
}

void UNetworkNews::Deinitialize()
{
	GEngine->OnNetworkFailure().Remove(NetworkHandle);
	GEngine->OnTravelFailure().Remove(TravelHandle);
	Super::Deinitialize();
}

void UNetworkNews::Host(const UObject& World, Mode Played)
{
	Message.Empty();
	UGameplayStatics::OpenLevel(&World, Map, true, Played == Mode::Deathmatch ? FString(TEXT("listen?")) + Deathmatch : FString(TEXT("listen")));
}

Mode UNetworkNews::GetMode(const UWorld& World) { return World.URL.HasOption(Deathmatch) ? Mode::Deathmatch : Mode::Mission; }

void UNetworkNews::Join(APlayerController& Player, const FString& Address)
{
	Message = TEXT("LOOKING FOR ") + Address + TEXT("...");
	Asked = FPlatformTime::Seconds();
	Player.ClientTravel(Address, TRAVEL_Absolute);
}

void UNetworkNews::Watch(UWorld& World)
{
	const FWorldContext* Context = GEngine->GetWorldContextFromWorld(&World);
	if (!Context || !Context->PendingNetGame) return;
	const UNetDriver* Driver = Context->PendingNetGame->NetDriver;
	const bool bAnswers = Driver && Driver->ServerConnection && Driver->ServerConnection->GetConnectionState() == USOCK_Open;
	if (bAnswers || FPlatformTime::Seconds() - Asked < Patience) return;
	GEngine->CancelPending(&World);
	Message = TEXT("NO GAME ANSWERS AT THIS ADDRESS");
}

void UNetworkNews::Leave(const UObject& World)
{
	Message.Empty();
	UGameplayStatics::OpenLevel(&World, Map);
}

void UNetworkNews::OnNetworkFailure(UWorld*, UNetDriver*, ENetworkFailure::Type Failure, const FString& Why)
{
	UE_LOG(LogMeylan, Warning, TEXT("Network: %s, %s"), ENetworkFailure::ToString(Failure), *Why);
	switch (Failure)
	{
		case ENetworkFailure::ConnectionLost:
		case ENetworkFailure::FailureReceived: Message = TEXT("THE GAME OF THE OTHER COMPUTER IS OVER"); break;
		case ENetworkFailure::ConnectionTimeout:
		case ENetworkFailure::PendingConnectionFailure: Message = Why.Contains(TEXT("FULL")) ? TEXT("THIS GAME IS FULL") : TEXT("NO GAME ANSWERS AT THIS ADDRESS"); break;
		case ENetworkFailure::OutdatedClient:
		case ENetworkFailure::OutdatedServer: Message = TEXT("THE OTHER COMPUTER HAS ANOTHER VERSION OF THE GAME"); break;
		default: Message = TEXT("THE NETWORK DOES NOT WORK"); break;
	}
}

void UNetworkNews::OnTravelFailure(UWorld*, ETravelFailure::Type Failure, const FString& Why)
{
	UE_LOG(LogMeylan, Warning, TEXT("Travel: %s, %s"), ETravelFailure::ToString(Failure), *Why);
	if (Message.IsEmpty() || Message.StartsWith(TEXT("LOOKING"))) Message = TEXT("THIS GAME CANNOT BE JOINED");
}
