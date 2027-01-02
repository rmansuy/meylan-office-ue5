#include "Stage/MissionActor.h"

#include <exception>

#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MeylanOffice.h"
#include "Network/NetworkLink.h"
#include "Network/NetworkNews.h"
#include "Stage/BloodView.h"
#include "Stage/CharacterView.h"
#include "Stage/DebrisView.h"
#include "Stage/FloodView.h"
#include "Stage/GrenadeView.h"
#include "Stage/MenuDesk.h"
#include "Stage/OfficeActor.h"
#include "Stage/PartsView.h"
#include "Stage/PlayerPawn.h"
#include "Stage/MusicBox.h"
#include "Stage/RideView.h"
#include "Stage/SkyView.h"
#include "Stage/SoundBox.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"
#include "looks/axe_model.h"
#include "looks/grenade_model.h"
#include "looks/helicopter_model.h"
#include "looks/parachute_model.h"
#include "looks/pickup_model.h"
#include "looks/sky_life.h"
#include "looks/title_view.h"
#include "looks/truck_model.h"

AMissionActor::AMissionActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;  // the menu
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto Add = [this]<typename T>(TObjectPtr<T>& Place, const TCHAR* Name) {
		Place = CreateDefaultSubobject<T>(Name);
		Place->SetupAttachment(RootComponent);
	};
	Add(Truck, TEXT("Truck"));
	Add(Helicopter, TEXT("Helicopter"));
	Add(Parachute, TEXT("Parachute"));
	Add(Axes, TEXT("Axes"));
	Add(Items, TEXT("Items"));
	Add(DebrisMeshes, TEXT("Debris"));
	Add(Thrown, TEXT("Grenades"));
	Add(Sky, TEXT("Sky"));
	Add(Leaving, TEXT("Ride"));
	Add(Birds, TEXT("Birds"));
	Birds->bShadows = false;
	Add(Stains, TEXT("Blood"));
	Add(Water, TEXT("Water"));
}

AMissionActor::~AMissionActor() = default;

void AMissionActor::BeginPlay()
{
	Super::BeginPlay();
	for (AOfficeActor* Found : TActorRange<AOfficeActor>(GetWorld())) Office = Found;
	if (!Office)
	{
		UE_LOG(LogMeylan, Error, TEXT("There is no OfficeActor in this level"));
		return;
	}
	try
	{
		Sounds = NewObject<USoundBox>(this);
		Music = NewObject<UMusicBox>(this);
		Sounds->LoadWords(FPaths::ProjectContentDir() / TEXT("Data/voices.txt"));
		Rules = std::make_unique<Game>(Office->GetLevel(), FScreenTour().IsOn() ? 1 : FPlatformTime::Cycles(), Tour.IsOn() ? Tour.GetMode() : UNetworkNews::GetMode(*GetWorld()));
		for (int32 I = 1; I < Tour.GetPlayers(); ++I) Rules->join();
		bWatches = Tour.IsOn() ? Tour.GetWatch().IsSet() : GetNetMode() == NM_ListenServer && UNetworkNews::OnlyWatches(*GetWorld());
		if (bWatches) Rules->only_watch();
		if (Tour.IsOn()) Rules->watch(FMath::Min(Tour.GetMe(), static_cast<int32>(Rules->players().size()) - 1));
	}
	catch (const std::exception& Error)
	{
		UE_LOG(LogMeylan, Error, TEXT("%s"), UTF8_TO_TCHAR(Error.what()));
		return;
	}
	if (Rules->mission())
	{
		LoloView = NewObject<UCharacterView>(this, TEXT("Lolo"));
		LoloView->SetupAttachment(RootComponent);
		LoloView->RegisterComponent();
		LoloView->DressLolo(Office->GetSurfaces());
	}
	Link = NewObject<UNetworkLink>(this);
	Link->Start(*Rules);
	if (!Tour.IsOn() || Tour.GetMenu() != Menu::Page::Closed)
	{
		Desk = NewObject<UMenuDesk>(this);
		Desk->Start(Tour.IsOn() ? Tour.GetMenu() : Link->IsOn() ? Menu::Page::Closed : Menu::Page::Title,
			Link->IsGuest() ? Menu::Role::Guest : Link->IsOn() ? Menu::Role::Host : Menu::Role::Alone);
		Rules->set_difficulty(Desk->GetMenu().settings().difficulty);
	}
	Shown = Ride(Office->GetLevel());
	if (Tour.GetRide() >= 0) Shown.update(Ride::kMessage + Tour.GetRide());
	for (float Time = 0; Time < Tour.GetAdvance(); Time += 1.0f / 60) Rules->update({}, 1.0f / 60);
}

FString AMissionActor::GetNews() const
{
	if (Link && Link->IsOn()) return Link->GetNews();
	const UNetworkNews* Network = GetGameInstance()->GetSubsystem<UNetworkNews>();
	return Network ? Network->GetMessage() : FString();
}

FString AMissionActor::GetWords() const { return Sounds ? Sounds->GetWords() : FString(); }

void AMissionActor::RunMenu(APlayerController& Player, float Seconds)
{
	const Menu::Action Done = Desk->Tick(Player, Seconds);
	const Settings& Chosen = Desk->GetMenu().settings();
	if (!Link->IsGuest()) Rules->set_difficulty(Chosen.difficulty);
	Sounds->SetVolumes(static_cast<float>(Chosen.voices) / Settings::kLoudest, static_cast<float>(Chosen.noises) / Settings::kLoudest);
	if (Done == Menu::Action::Quit) UKismetSystemLibrary::QuitGame(this, &Player, EQuitPreference::Quit, false);
	UNetworkNews& Network = *GetGameInstance()->GetSubsystem<UNetworkNews>();
	Network.Watch(*GetWorld());
	if (Done == Menu::Action::Host) return Network.Host(*this, Chosen.mode, Chosen.host_watches);
	if (Done == Menu::Action::Join) Network.Join(Player, UTF8_TO_TCHAR(Chosen.address.c_str()));
	if (Done == Menu::Action::GoToTitle && Link->IsOn()) return Network.Leave(*this);
	if (Done == Menu::Action::PlayAgain || Done == Menu::Action::GoToTitle)
	{
		Controls Again;
		Again.restart = true;
		Rules->update(Again, 0);
		Spilt = {};
		Flying = {};
		Sounds->StopVoices();
		Music->Stop();
		TitleTime = 0;
	}
	// The first screen moves; the pause stops everything, the sounds included. With other computers, nothing stops.
	const bool bPause = Desk->IsOpen() && !Desk->IsTitle() && !Link->IsOn();
	if (bPause != UGameplayStatics::IsGamePaused(this)) UGameplayStatics::SetGamePaused(this, bPause);
	TitleTime += Seconds;
}

void AMissionActor::Watch(const Spectator::Orders& Orders, float Seconds)
{
	Spectator::Orders Given = Orders;
	if (Tour.GetWatch()) Given.change_view = Watching.view() != *Tour.GetWatch();
	Watching.follow(*Rules, Given, Seconds);
}

const Player* AMissionActor::Seer() const { return bWatches && Watching.view() != Spectator::View::Eyes ? nullptr : &Rules->me(); }

Camera AMissionActor::Look() const
{
	if (bWatches && !Watching.sees_somebody()) return TitleView::camera(TitleTime);
	if (Desk && Desk->IsTitle()) return TitleView::camera(TitleTime);
	const bool bPlayer = !Tour.IsOn() || Tour.ShowsPlayer();
	if (bWatches && bPlayer && !GetRide().on()) return Watching.camera();
	return GetRide().on() && bPlayer ? GetRide().camera() : Tour.Look(*Rules);
}

void AMissionActor::Tick(float Seconds)
{
	Super::Tick(Seconds);
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	APlayerPawn* Pawn = Player ? Cast<APlayerPawn>(Player->GetPawn()) : nullptr;
	if (!Rules || !Pawn) return;
	const float Step = FMath::Min(Seconds, 0.1f);
	if (Desk) RunMenu(*Player, Seconds);
	const bool bMenu = Desk && Desk->IsOpen(), bTitle = Desk && Desk->IsTitle();
	const bool bRuns = !bMenu || Link->IsOn();
	Spectator::Orders Orders;
	if (bRuns && !Tour.IsFrozen())
	{
		Controls Wanted = bMenu ? Controls() : Pawn->ReadControls(Rules->over());
		if (Desk)
		{
			const float Mouse = Desk->TakesMoves() ? 0 : Desk->GetMenu().settings().mouse / 10.0f;
			Wanted.turn *= Mouse;
			Wanted.look_up *= Mouse;
			if (Desk->TakesClicks()) Wanted.shoot = false;
		}
		if (bWatches)
		{
			if (!bMenu) Orders = Pawn->ReadOrders();
			if (Desk && Desk->TakesMoves()) Orders.fly.turn = Orders.fly.look_up = 0;
			if (Desk && Desk->TakesClicks()) Orders.next = 0;
			const bool bAgain = Wanted.restart;
			Wanted = {};
			Wanted.restart = bAgain;
		}
		if (Link->IsOn()) Link->Play(Wanted, FMath::Min(Seconds, 0.25f));  // the others do not wait for a slow picture
		else Rules->update(Wanted, Step);
		Flying.follow(*Rules, Step);
		Spilt.follow(*Rules, Step);
	}

	if (bWatches) Watch(Orders, Step);

	const Camera Eyes = Look();
	Pawn->Show(*Rules, Eyes, Tour.ShowsPlayer() && !bTitle && !GetRide().on() && Seer() && !(bWatches && !Watching.sees_somebody()), Office->GetSurfaces());
	Tour.Tick(Seconds);
	if (Desk) MouseCheck.Tick(*Player, *Desk, *Rules, Seconds);
	ShowPeople(Step);
	ShowPlayers(Step);
	ShowVehicles();
	Leaving->Show(GetRide(), Office->GetSurfaces());
	ShowAxes();
	Items->Show(PickupModel(Rules->pickups()).parts());
	ShowGrenades(Step);
	Day.follow(*Rules, bRuns ? Step : 0);
	const Daylight Hour = Tour.GetNight() >= 0 ? Daylight(Tour.GetNight()) : Day;
	Sky->Show(Hour);
	Office->ShowNight(Hour.night());
	if (!UGameplayStatics::IsGamePaused(this)) SkyTime += Seconds;
	Birds->Show(SkyLife(SkyTime, Hour.night()).parts(), Office->GetSurfaces());
	Stains->Show(Spilt);
	Water->Show(Rules->flood(), Rules->elapsed());
	Office->ShowWindows(Rules->broken());
	Office->ShowWreckage(Rules->wreckage());
	DebrisMeshes->Show(Flying, Rules->impacts(), Eyes.position, Office->GetSurfaces());
	if (bRuns) PlaySounds(Step);
}

void AMissionActor::ShowPeople(float Seconds)
{
	const Mission* Story = Rules->mission();
	if (!Story)  // a deathmatch: a guest only learns it from the other computer
	{
		if (LoloView) LoloView->SetVisibility(false, true);
		for (const auto& [Number, View] : HackerViews) View->DestroyComponent();
		HackerViews.Empty();
		return;
	}
	ShowLolo(*Story, Seconds);

	TSet<int32> Here;
	for (const Hacker& Who : Story->hackers())
	{
		Here.Add(Who.number);
		TObjectPtr<UCharacterView>& View = HackerViews.FindOrAdd(Who.number);
		if (!View)
		{
			View = NewObject<UCharacterView>(this);
			View->SetupAttachment(RootComponent);
			View->RegisterComponent();
			View->DressHacker(Who.kind, Office->GetSurfaces());
			if (Who.armed) View->Arm(Who.gun().weapon);
		}
		View->Show(Who, Seconds);
	}
	for (auto It = HackerViews.CreateIterator(); It; ++It)
	{
		if (Here.Contains(It.Key())) continue;
		It.Value()->DestroyComponent();
		It.RemoveCurrent();
	}
}

void AMissionActor::ShowLolo(const Mission& Story, float Seconds)
{
	const Hunt* Chase = Rules->hunt();
	const Player* Played = Chase && Chase->lolo() != Hunt::kNobody ? &Rules->players()[Chase->lolo()] : nullptr;
	const bool bCarried = Rules->lolo_carried();
	const bool bFights = Played && !Played->down() && !bCarried;
	// First: it also shows the flash of the weapon, which Show() then hides.
	LoloView->SetVisibility(Story.state() != Mission::State::Lost && !GetRide().on() && (!Played || Played != Seer()), true);  // otherwise in the truck, on the motorbike, or the one who looks
	if (bFights) LoloView->Show(*Played, Seconds);
	else LoloView->Show(Story.lolo(), bCarried, Seconds);
	LoloView->HideGun(!bFights);
	if (Rules->hands_full() && Seer())
	{ // The one who looks carries them: placed from here, since the copy from the host is late, and aside, to see the way.
		Lolo Near = Story.lolo();
		Near.be_played(Rules->feet(), Rules->camera().yaw, -1, true);
		LoloView->Show(Near, true, 0);
		const FVector OnShoulder(15, 30, 0);  // ahead, right, up
		LoloView->AddWorldOffset(FUnits::Look(Rules->camera().yaw, 0).RotateVector(OnShoulder));
	}
}

void AMissionActor::ShowPlayers(float Seconds)
{
	const std::vector<Player>& Players = Rules->players();
	const int32 Roro = Rules->hunt() ? Rules->hunt()->roro() : Hunt::kNobody;
	if (Dressed != Rules->mode() || DressedRoro != Roro)
	{
		for (const auto& [Number, View] : PlayerViews) View->DestroyComponent();
		PlayerViews.Empty();
		Dressed = Rules->mode();
		DressedRoro = Roro;
	}
	const Hunt* Chase = Rules->hunt();
	const auto IsShown = [&](int32 Number) {
		if (Chase && Chase->is_lolo(Number)) return false;
		return Number < static_cast<int32>(Players.size()) && &Players[Number] != Seer() && !Players[Number].gone() && !Players[Number].aloft() && !GetRide().on();
	};
	for (auto It = PlayerViews.CreateIterator(); It; ++It)
	{
		// Who comes back after a fall has another body.
		if (IsShown(It.Key()) && !(It.Value()->IsSimulatingPhysics() && !Players[It.Key()].down())) continue;
		It.Value()->DestroyComponent();
		It.RemoveCurrent();
	}
	for (int32 Number = 0; Number < static_cast<int32>(Players.size()); ++Number)
	{
		if (!IsShown(Number)) continue;
		TObjectPtr<UCharacterView>& View = PlayerViews.FindOrAdd(Number);
		if (!View)
		{
			View = NewObject<UCharacterView>(this);
			View->SetupAttachment(RootComponent);
			View->RegisterComponent();
			if (Chase && Number != Roro) View->DressHacker(HackerKind::Regular, Office->GetSurfaces());
			else View->DressTeammate(Office->GetSurfaces(), Number == Roro);
		}
		View->Show(Players[Number], Seconds);
	}
}

void AMissionActor::ShowVehicles()
{
	USurfaceLibrary& Surfaces = Office->GetSurfaces();
	const Mission* Story = Rules->mission();
	const TruckModel Theirs(Story ? Story->truck() : ::Truck());
	Truck->Show(Theirs.parts(), Surfaces);
	Truck->Show(Theirs.meshes());
	// Those who come together jump from the same helicopter.
	constexpr float SameOne = 8;  // metres
	std::vector<Vec3> Helicopters;
	std::vector<HelicopterModel::Part> InTheAir;
	std::vector<ParachuteModel::Part> Open;
	const auto Add = [&](const Player& Who) {
		if (Who.gone()) return;
		const Arrival& Coming = Who.arrival();
		const ParachuteModel Canopy(Coming, Who.feet());
		Open.insert(Open.end(), Canopy.parts().begin(), Canopy.parts().end());
		if (!Coming.helicopter_here()) return;
		const Vec3 Place = Coming.helicopter();
		for (const Vec3& Other : Helicopters)
			if (const Vec3 Way = Place - Other; dot(Way, Way) < SameOne * SameOne) return;
		Helicopters.push_back(Place);
		const HelicopterModel Drawn(Coming);
		InTheAir.insert(InTheAir.end(), Drawn.parts().begin(), Drawn.parts().end());
	};
	Add(Rules->me());
	for (const Player& Who : Rules->players())
		if (&Who != &Rules->me()) Add(Who);
	Helicopter->Show(InTheAir, Surfaces);
	Parachute->Show(Open, Surfaces);
}

void AMissionActor::ShowGrenades(float Seconds)
{
	std::vector<MeshPart> Parts;
	for (const Player& Who : Rules->players())
	{
		const GrenadeModel Theirs(Who.grenades());
		if (!Who.gone()) Parts.insert(Parts.end(), Theirs.parts().begin(), Theirs.parts().end());
	}
	Thrown->Show(Parts, Rules->blasts(), Seconds);
}

void AMissionActor::ShowAxes()
{
	std::vector<MeshPart> Parts;
	const auto Add = [&](AxeModel::Owner Whose, const std::optional<AxePlace>& Place, bool bTaken) {
		if (!Place || bTaken) return;
		const AxeModel Waiting = AxeModel::leaning(Whose, *Place);
		Parts.insert(Parts.end(), Waiting.parts().begin(), Waiting.parts().end());
	};
	const Level& Place = Rules->level();
	Add(AxeModel::Owner::Player, Place.axe, !Rules->axe_waits());
	Add(AxeModel::Owner::Lolo, Place.lolo_axe, !Rules->mission() || Rules->hunt() || Rules->mission()->lolo().has_axe());
	Axes->Show(Parts);
}

void AMissionActor::PlaySounds(float Seconds)
{
	if (Tour.IsFrozen()) return;
	Sounds->Listen(*Rules);
	for (const SoundCue& Cue : Director.listen(*Rules, Seconds, Sounds->IsTalking())) Sounds->Play(Cue);
	const MusicDirector::Mood Mood = Conductor.follow(*Rules, Seconds);
	const float OfMusic = static_cast<float>(Desk ? Desk->GetMenu().settings().music : Settings().music) / Settings::kLoudest;
	Music->Play(Mood, Conductor.fights(), Sounds->IsTalking(), OfMusic, Seconds);
	if (!Rules->mission()) return;
	Sounds->MoveLolo(SoundDirector::mouth(*Rules->mission()));
	const Hacker* Boss = Rules->mission()->boss();
	Sounds->MoveBoss(Boss ? std::optional(SoundDirector::mouth(*Boss)) : std::nullopt);
}
