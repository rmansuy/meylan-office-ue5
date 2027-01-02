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
// In the address of the level, for the modes that are not the usual one.
const TPair<Mode, const TCHAR*> Options[] = {{Mode::Deathmatch, TEXT("deathmatch")}, {Mode::Hunt, TEXT("hunt")}, {Mode::Rescue, TEXT("roro")}};
const TCHAR* const Watches = TEXT("watch");  // the host does not play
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

void UNetworkNews::Host(const UObject& World, Mode Played, bool bOnlyWatches)
{
	Message.Empty();
	FString Address = TEXT("listen");
	for (const auto& [Which, Option] : Options)
		if (Which == Played) Address += FString(TEXT("?")) + Option;
	if (bOnlyWatches) Address += FString(TEXT("?")) + Watches;
	UGameplayStatics::OpenLevel(&World, Map, true, Address);
}

Mode UNetworkNews::GetMode(const UWorld& World)
{
	for (const auto& [Which, Option] : Options)
		if (World.URL.HasOption(Option)) return Which;
	return Mode::Mission;
}

bool UNetworkNews::OnlyWatches(const UWorld& World) { return World.URL.HasOption(Watches); }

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
