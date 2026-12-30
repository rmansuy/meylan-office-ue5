#include "Stage/MissionActor.h"

#include <exception>

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "MeylanOffice.h"
#include "Stage/CharacterView.h"
#include "Stage/OfficeActor.h"
#include "Stage/PartsView.h"
#include "Stage/PlayerPawn.h"
#include "Stage/SoundBox.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"
#include "looks/helicopter_model.h"
#include "looks/parachute_model.h"
#include "looks/truck_model.h"

AMissionActor::AMissionActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto Add = [this]<typename T>(TObjectPtr<T>& Place, const TCHAR* Name) {
		Place = CreateDefaultSubobject<T>(Name);
		Place->SetupAttachment(RootComponent);
	};
	Add(Truck, TEXT("Truck"));
	Add(Helicopter, TEXT("Helicopter"));
	Add(Parachute, TEXT("Parachute"));
	Add(Impacts, TEXT("Impacts"));
	Impacts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Impacts->SetNumCustomDataFloats(6);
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
		Sounds->LoadWords(FPaths::ProjectContentDir() / TEXT("Data/voices.txt"));
		Rules = std::make_unique<Game>(Office->GetLevel(), FScreenTour().IsOn() ? 1 : FPlatformTime::Cycles());
	}
	catch (const std::exception& Error)
	{
		UE_LOG(LogMeylan, Error, TEXT("%s"), UTF8_TO_TCHAR(Error.what()));
		return;
	}
	Impacts->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/SM_Block.SM_Block")));
	Impacts->SetMaterial(0, Office->GetSurfaces().Find({}, true));
	if (Rules->mission())
	{
		LoloView = NewObject<UCharacterView>(this, TEXT("Lolo"));
		LoloView->SetupAttachment(RootComponent);
		LoloView->RegisterComponent();
		LoloView->DressLolo(Office->GetSurfaces());
	}
	for (float Time = 0; Time < Tour.GetAdvance(); Time += 1.0f / 60) Rules->update({}, 1.0f / 60);
}

FString AMissionActor::GetWords() const { return Sounds ? Sounds->GetWords() : FString(); }

void AMissionActor::Tick(float Seconds)
{
	Super::Tick(Seconds);
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	APlayerPawn* Pawn = Player ? Cast<APlayerPawn>(Player->GetPawn()) : nullptr;
	if (!Rules || !Pawn) return;
	const float Step = FMath::Min(Seconds, 0.1f);
	if (!Tour.IsFrozen()) Rules->update(Pawn->ReadControls(Rules->won() || Rules->lost()), Step);

	Pawn->Show(*Rules, Tour.Look(*Rules), Tour.ShowsPlayer(), Office->GetSurfaces());
	Tour.Tick(Seconds);
	ShowPeople(Step);
	ShowVehicles();
	ShowImpacts();
	PlaySounds(Step);
}

void AMissionActor::ShowPeople(float Seconds)
{
	const Mission* Story = Rules->mission();
	if (!Story) return;
	LoloView->Show(Story->lolo(), Story->kidnapper() != nullptr, Seconds);
	LoloView->SetVisibility(Story->state() != Mission::State::Lost, true);  // otherwise in the truck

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
	Truck->Show(bTruck ? TruckModel(Story->truck()).parts() : std::vector<TruckModel::Part>(), Surfaces);
	const Arrival& Coming = Rules->arrival();
	Helicopter->Show(Coming.helicopter_here() ? HelicopterModel(Coming).parts() : std::vector<HelicopterModel::Part>(), Surfaces);
	Parachute->Show(ParachuteModel(Coming, Rules->feet()).parts(), Surfaces);
}

void AMissionActor::ShowImpacts()
{
	const std::vector<Vec3>& Places = Rules->impacts();
	const int32 Count = static_cast<int32>(Places.size());
	const FVector Last = Places.empty() ? FVector::ZeroVector : FUnits::Place(Places.back());
	if (Count == Impacts->GetInstanceCount() && Last == LastImpact) return;
	LastImpact = Last;
	Impacts->ClearInstances();
	const float Black[] = {0.05f, 0.05f, 0.05f, 0.9f, 0, 0};
	for (const Vec3& Place : Places)
		Impacts->SetCustomData(Impacts->AddInstance(FTransform(FQuat::Identity, FUnits::Place(Place), FVector(0.04)), true), MakeArrayView(Black));
}

void AMissionActor::PlaySounds(float Seconds)
{
	if (Tour.IsFrozen()) return;
	for (const SoundCue& Cue : Director.listen(*Rules, Seconds, Sounds->IsTalking())) Sounds->Play(Cue);
	if (!Rules->mission()) return;
	Sounds->MoveLolo(SoundDirector::mouth(*Rules->mission()));
	const Hacker* Boss = Rules->mission()->boss();
	Sounds->MoveBoss(Boss ? std::optional(SoundDirector::mouth(*Boss)) : std::nullopt);
}
