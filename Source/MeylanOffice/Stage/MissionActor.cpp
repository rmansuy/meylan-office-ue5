#include "Stage/MissionActor.h"

#include <exception>

#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MeylanOffice.h"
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
#include "looks/helicopter_model.h"
#include "looks/parachute_model.h"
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
		Rules = std::make_unique<Game>(Office->GetLevel(), FScreenTour().IsOn() ? 1 : FPlatformTime::Cycles());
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
	if (!Tour.IsOn() || Tour.GetMenu() != Menu::Page::Closed)
	{
		Desk = NewObject<UMenuDesk>(this);
		Desk->Start(Tour.IsOn() ? Tour.GetMenu() : Menu::Page::Title);
		Rules->set_difficulty(Desk->GetMenu().settings().difficulty);
	}
	Shown = Ride(Office->GetLevel());
	if (Tour.GetRide() >= 0) Shown.update(Ride::kMessage + Tour.GetRide());
	for (float Time = 0; Time < Tour.GetAdvance(); Time += 1.0f / 60) Rules->update({}, 1.0f / 60);
}

FString AMissionActor::GetWords() const { return Sounds ? Sounds->GetWords() : FString(); }

void AMissionActor::RunMenu(APlayerController& Player, float Seconds)
{
	const Menu::Action Done = Desk->Tick(Player, Seconds);
	const Settings& Chosen = Desk->GetMenu().settings();
	Rules->set_difficulty(Chosen.difficulty);
	Sounds->SetVolumes(static_cast<float>(Chosen.voices) / Settings::kLoudest, static_cast<float>(Chosen.noises) / Settings::kLoudest);
	if (Done == Menu::Action::Quit) UKismetSystemLibrary::QuitGame(this, &Player, EQuitPreference::Quit, false);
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
	// The first screen moves; the pause stops everything, the sounds included.
	const Menu::Page Page = Desk->GetMenu().page();
	const bool bPause = Page == Menu::Page::Pause || (Page == Menu::Page::Options && Desk->GetMenu().opened_from() == Menu::Page::Pause);
	if (bPause != UGameplayStatics::IsGamePaused(this)) UGameplayStatics::SetGamePaused(this, bPause);
	TitleTime += Seconds;
}

Camera AMissionActor::Look() const
{
	const bool bTitle = Desk && Desk->IsOpen() && !UGameplayStatics::IsGamePaused(this);
	if (bTitle) return TitleView::camera(TitleTime);
	const bool bPlayer = !Tour.IsOn() || Tour.ShowsPlayer();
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
	const bool bMenu = Desk && Desk->IsOpen(), bTitle = bMenu && !UGameplayStatics::IsGamePaused(this);
	if (!bMenu && !Tour.IsFrozen())
	{
		Controls Wanted = Pawn->ReadControls(Rules->won() || Rules->lost());
		if (Desk)
		{
			const float Mouse = Desk->TakesMoves() ? 0 : Desk->GetMenu().settings().mouse / 10.0f;
			Wanted.turn *= Mouse;
			Wanted.look_up *= Mouse;
			if (Desk->TakesClicks()) Wanted.shoot = false;
		}
		Rules->update(Wanted, Step);
		Flying.follow(*Rules, Step);
		Spilt.follow(*Rules, Step);
	}

	const Camera Eyes = Look();
	Pawn->Show(*Rules, Eyes, Tour.ShowsPlayer() && !bTitle && !GetRide().on(), Office->GetSurfaces());
	Tour.Tick(Seconds);
	ShowPeople(Step);
	ShowVehicles();
	Leaving->Show(GetRide(), Office->GetSurfaces());
	ShowAxes();
	Thrown->Show(Rules->grenades(), Step);
	Day.follow(*Rules, bMenu ? 0 : Step);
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
	if (!bMenu) PlaySounds(Step);
}

void AMissionActor::ShowPeople(float Seconds)
{
	const Mission* Story = Rules->mission();
	if (!Story) return;
	LoloView->Show(Story->lolo(), Story->kidnapper() != nullptr, Seconds);
	LoloView->SetVisibility(Story->state() != Mission::State::Lost && !GetRide().on(), true);  // otherwise in the truck, or on the motorbike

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

void AMissionActor::ShowVehicles()
{
	USurfaceLibrary& Surfaces = Office->GetSurfaces();
	const Mission* Story = Rules->mission();
	const bool bTruck = Story && Story->truck().state() != ::Truck::State::Away;
	const TruckModel Theirs(bTruck ? Story->truck() : ::Truck());
	Truck->Show(bTruck ? Theirs.parts() : std::vector<TruckModel::Part>(), Surfaces);
	Truck->Show(bTruck ? Theirs.meshes() : std::vector<MeshPart>());
	const Arrival& Coming = Rules->arrival();
	Helicopter->Show(Coming.helicopter_here() ? HelicopterModel(Coming).parts() : std::vector<HelicopterModel::Part>(), Surfaces);
	Parachute->Show(ParachuteModel(Coming, Rules->feet()).parts(), Surfaces);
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
	Add(AxeModel::Owner::Player, Place.axe, Rules->arsenal().has(WeaponKind::Axe));
	Add(AxeModel::Owner::Lolo, Place.lolo_axe, Rules->mission() && Rules->mission()->lolo().has_axe());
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
