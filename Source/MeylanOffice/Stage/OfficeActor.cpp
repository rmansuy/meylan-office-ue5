#include "Stage/OfficeActor.h"

#include <algorithm>
#include <exception>

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeylanOffice.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Stage/BlockMesh.h"
#include "Stage/FurnitureLibrary.h"
#include "Stage/OutdoorLibrary.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"
#include "looks/broken_pane.h"

namespace
{
constexpr float SquareSide = 12;  // metres
constexpr float LightsOn = 0.35f;  // from 0, the afternoon, to 1, the night
constexpr float StreetLight = 130;  // candelas

// The office is cut in squares: the ones that are not seen cost nothing.
FIntPoint Square(Vec3 At) { return FIntPoint(FMath::FloorToInt(At.x / SquareSide), FMath::FloorToInt(At.z / SquareSide)); }

// Large plain blocks: they are cubes of Unreal, which Lumen knows even when they are off the screen.
bool IsPlain(const Box& Block)
{
	return Block.shape == Shape::Box && Block.bevel <= 0 && !Block.glass && !FSurfaceKey::Of(Block).HasPicture();
}
}

AOfficeActor::AOfficeActor()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void AOfficeActor::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	if (bBuilt || IsTemplate() || !GetWorld() || IsRunningCommandlet()) return;
	bBuilt = true;
	Build();
}

void AOfficeActor::Build()
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / MapFile);
	try
	{
		Map = Level::load(TCHAR_TO_UTF8(*Path));
	}
	catch (const std::exception& Error)
	{
		UE_LOG(LogMeylan, Error, TEXT("%s"), UTF8_TO_TCHAR(Error.what()));
		return;
	}
	Surfaces = NewObject<USurfaceLibrary>(this, NAME_None, RF_Transient);
	FindOwners();

	AddCubes();
	AddFurniture();
	AddOutdoors();
	AddFurnitureWalls();
	AddShapes();
	AddBreakables();
	AddLand();
	AddNightLights();
	AddLabels();
	UE_LOG(LogMeylan, Display, TEXT("Office built in %d parts"), Parts.Num());
}

void AOfficeActor::AddShapes()
{
	TMap<FIntPoint, FBlockMesh> Near;
	for (const auto* Blocks : {&Map.boxes, &Map.outside, &Map.scenery})
		for (const Box& Block : *Blocks)
			if (!Block.hidden && !Block.glass && !IsPlain(Block) && OwnerOf(Block) == INDEX_NONE) Near.FindOrAdd(Square((Block.min + Block.max) * 0.5f)).Add(Block);

	TBitArray<> Broken(false, static_cast<int32>(Map.models.size()));  // drawn with what breaks
	for (const Fragile& One : Map.fragiles)
		if (One.furniture) Broken.SetRange(static_cast<int32>(Map.furniture[*One.furniture].first), static_cast<int32>(Map.furniture[*One.furniture].count), true);
	TMap<FIntPoint, std::vector<ModelVertex>> Models;
	for (std::size_t I = 0; I + 2 < Map.models.size(); I += 3)
	{
		if (Replaced[I] || Broken[I]) continue;
		std::vector<ModelVertex>& Group = Models.FindOrAdd(Square(Map.models[I].position));
		Group.insert(Group.end(), Map.models.begin() + I, Map.models.begin() + I + 3);
	}
	for (const auto& [Place, Triangles] : Models) Near.FindOrAdd(Place).Add(Triangles);
	for (const auto& [Place, Mesh] : Near) Mesh.Show(*AddMesh(true), *Surfaces);
}

void AOfficeActor::FindOwners()
{
	BlockOwners.Init(INDEX_NONE, static_cast<int32>(Map.boxes.size()));
	DecorOwners.Init(INDEX_NONE, static_cast<int32>(Map.scenery.size()));
	FurnitureOwners.Init(INDEX_NONE, static_cast<int32>(Map.furniture.size()));
	for (std::size_t I = 0; I < Map.fragiles.size(); ++I)
	{
		for (const std::size_t Block : Map.fragiles[I].blocks) BlockOwners[Block] = static_cast<int32>(I);
		for (const std::size_t Block : Map.fragiles[I].decor) DecorOwners[Block] = static_cast<int32>(I);
		if (Map.fragiles[I].furniture) FurnitureOwners[*Map.fragiles[I].furniture] = static_cast<int32>(I);
	}
	Shown.SetNum(static_cast<int32>(Map.fragiles.size()));
	States.assign(Map.fragiles.size(), Wreckage::State::Whole);
}

int32 AOfficeActor::OwnerOf(const Box& Block) const
{
	const auto In = [&](const std::vector<Box>& Blocks) { return !Blocks.empty() && &Block >= &Blocks.front() && &Block <= &Blocks.back(); };
	if (In(Map.boxes)) return BlockOwners[&Block - Map.boxes.data()];
	return In(Map.scenery) ? DecorOwners[&Block - Map.scenery.data()] : INDEX_NONE;
}

void AOfficeActor::Remember(int32 What, UInstancedStaticMeshComponent* Group, int32 Number, const FTransform& Place, bool bLight)
{
	if (What != INDEX_NONE) Shown[What].Add({Group, Number, Place, bLight});
}

void AOfficeActor::AddBreakables()
{
	const auto Need = [this](FIntPoint Where) { if (!Breakables.Contains(Where)) Breakables.Add(Where, AddMesh(true)); };
	for (const Box& Block : Map.boxes)
		if (Block.glass) Need(Square((Block.min + Block.max) * 0.5f));
	for (const Fragile& One : Map.fragiles) Need(Square(One.middle()));
	for (const auto& [Where, Mesh] : Breakables) DrawBreakables(Where);
}

void AOfficeActor::DrawBreakables(FIntPoint Where)
{
	FBlockMesh Mesh;
	for (const Box& Block : Map.boxes)
	{
		if (!Block.glass || Square((Block.min + Block.max) * 0.5f) != Where) continue;
		const auto Same = [](Vec3 A, Vec3 B) { return A.x == B.x && A.y == B.y && A.z == B.z; };
		const bool bBroken = std::any_of(BrokenWindows.begin(), BrokenWindows.end(), [&](const Box& Other) { return Same(Other.min, Block.min) && Same(Other.max, Block.max); });
		if (bBroken) Mesh.AddShards(BrokenPane(Block).triangles());
		else Mesh.Add(Block);
	}
	for (std::size_t I = 0; I < Map.fragiles.size(); ++I)
	{
		const Fragile& One = Map.fragiles[I];
		if (States[I] == Wreckage::State::Gone || Square(One.middle()) != Where) continue;
		const bool bDark = States[I] == Wreckage::State::Dark;
		const auto Add = [&](const Box& Block) {
			const bool bLight = Block.surface.glow != Glow::None;
			if (Block.hidden || (IsPlain(Block) && !(bDark && bLight))) return;
			Box Now = Block;
			if (bDark && bLight)
			{
				Now.surface = {One.kind == Fragile::Kind::Lamp ? 0.7f : 0.25f, 0};
				Now.color = One.kind == Fragile::Kind::Lamp ? Vec3{0.22f, 0.22f, 0.21f} : Vec3{0.012f, 0.014f, 0.018f};
			}
			Mesh.Add(Now);
		};
		for (const std::size_t Block : One.blocks) Add(Map.boxes[Block]);
		for (const std::size_t Block : One.decor) Add(Map.scenery[Block]);
		if (!One.furniture) continue;
		const ModelPlace& Model = Map.furniture[*One.furniture];
		if (Model.count > 0 && !Replaced[static_cast<int32>(Model.first)]) Mesh.Add(std::vector<ModelVertex>(Map.models.begin() + Model.first, Map.models.begin() + Model.first + Model.count));
	}
	Mesh.Show(*Breakables[Where], *Surfaces);
}

void AOfficeActor::ShowWindows(const std::vector<Box>& Broken)
{
	if (Broken.size() == BrokenWindows.size()) return;
	// Only the squares where something changed: new ones, or all of them when a game starts again.
	TSet<FIntPoint> Changed;
	const bool bMore = Broken.size() > BrokenWindows.size();
	const std::vector<Box>& From = bMore ? Broken : BrokenWindows;
	for (std::size_t I = bMore ? BrokenWindows.size() : 0; I < From.size(); ++I) Changed.Add(Square((From[I].min + From[I].max) * 0.5f));
	BrokenWindows = Broken;
	for (const FIntPoint& Where : Changed)
		if (Breakables.Contains(Where)) DrawBreakables(Where);
}

void AOfficeActor::ShowWreckage(const Wreckage& Broken)
{
	if (Broken.count() == WreckageSeen) return;
	WreckageSeen = Broken.count();
	TSet<FIntPoint> Changed;
	for (std::size_t I = 0; I < Map.fragiles.size(); ++I)
	{
		const Wreckage::State Now = Broken.state(I);
		if (Now == States[I]) continue;
		States[I] = Now;
		Changed.Add(Square(Map.fragiles[I].middle()));
		// An instance cannot be hidden: it waits far under the ground.
		for (const FShown& One : Shown[static_cast<int32>(I)])
		{
			FTransform Place = One.Place;
			if (Now == Wreckage::State::Gone || (Now == Wreckage::State::Dark && One.bLight)) Place.AddToTranslation(FVector(0, 0, -100000));
			One.Group->UpdateInstanceTransform(One.Number, Place, false, true, true);
		}
	}
	for (const FIntPoint& Where : Changed) DrawBreakables(Where);
}

void AOfficeActor::AddLand()
{
	if (!Map.land) return;
	const Landscape::Mesh Land = Map.land->mesh();
	TArray<FVector> Places, Normals;
	TArray<FColor> Colors;
	for (std::size_t I = 0; I < Land.places.size(); ++I)
	{
		Places.Add(FUnits::Place(Land.places[I]));
		Normals.Add(FUnits::Direction(Land.normals[I]));
		Colors.Add(FColor(static_cast<uint8>(Land.open[I] * 255), static_cast<uint8>(Land.woods[I] * 255), 0));
	}
	UProceduralMeshComponent* Component = AddMesh(false);
	Component->CreateMeshSection(0, Places, TArray<int32>(Land.triangles.data(), static_cast<int32>(Land.triangles.size())), Normals, {}, Colors, {}, false);
	Component->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Land.M_Land")));

	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Woods;
	int32 Number = 0;
	for (const Landscape::Tree& Tree : Map.land->trees())
	{
		ModelPlace Where{Number % 5 == 0 ? "tree" : "fir", Tree.foot, {1, Tree.tall, 1}};
		for (const FOutdoorLibrary::FPiece& Piece : FOutdoorLibrary::Pieces(Where, Number))
		{
			UInstancedStaticMeshComponent*& Group = Woods.FindOrAdd(Piece.Mesh);
			if (!Group)
			{
				Group = AddGroup(Piece.Mesh, false);
				Group->bAffectDynamicIndirectLighting = Group->bAffectDistanceFieldLighting = false;
				Group->SetCastShadow(false);  // too far for them to be worth their cost
			}
			Group->AddInstance(Piece.Place);
		}
		++Number;
	}
	for (const auto& [Mesh, Group] : Woods) Group->RegisterComponent();
	UE_LOG(LogMeylan, Display, TEXT("%d trees around"), Number);
}

UProceduralMeshComponent* AOfficeActor::AddMesh(bool bShadows)
{
	UProceduralMeshComponent* Component = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
	Component->SetMobility(EComponentMobility::Static);
	Component->SetupAttachment(RootComponent);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetCastShadow(bShadows);
	Component->RegisterComponent();
	Parts.Add(Component);
	return Component;
}

void AOfficeActor::AddCubes()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/SM_Block.SM_Block"));
	TMap<TPair<FSurfaceKey, FIntPoint>, UInstancedStaticMeshComponent*> Groups;
	for (const auto* Blocks : {&Map.boxes, &Map.outside, &Map.scenery})
		for (const Box& Block : *Blocks)
		{
			if (Block.hidden || !IsPlain(Block)) continue;
			const FSurfaceKey Key = FSurfaceKey::Of(Block);
			UInstancedStaticMeshComponent*& Group = Groups.FindOrAdd({Key, Square((Block.min + Block.max) * 0.5f)});
			if (!Group)
			{
				Group = AddGroup(Cube, true);
				Group->SetMaterial(0, Surfaces->Find(Key, true));
				Group->SetNumCustomDataFloats(6);
			}
			const FVector Size = FUnits::Size(Block.max - Block.min) / 100.0;
			const int32 Number = Group->AddInstance(FTransform(FQuat::Identity, FUnits::Place((Block.min + Block.max) * 0.5f), Size));
			const float Data[] = {Block.color.x, Block.color.y, Block.color.z, Block.surface.roughness, Block.surface.metallic,
				static_cast<float>(FBlockMesh::Grain(Block))};
			Group->SetCustomData(Number, MakeArrayView(Data));
			FTransform Place;
			Group->GetInstanceTransform(Number, Place);
			Remember(OwnerOf(Block), Group, Number, Place, Block.surface.glow != Glow::None);
		}
	for (const auto& [Place, Group] : Groups) Group->RegisterComponent();
}

void AOfficeActor::AddFurniture()
{
	Replaced.Init(false, static_cast<int32>(Map.models.size()));
	TMap<TPair<UStaticMesh*, FIntPoint>, UInstancedStaticMeshComponent*> Groups;
	TMap<FString, int32> Numbers;
	for (std::size_t I = 0; I < Map.furniture.size(); ++I)
	{
		const ModelPlace& Where = Map.furniture[I];
		const TArray<FFurnitureLibrary::FPiece> Pieces = FFurnitureLibrary::Pieces(Where, Numbers.FindOrAdd(UTF8_TO_TCHAR(Where.name.c_str()))++);
		if (Pieces.IsEmpty()) continue;
		Replaced.SetRange(static_cast<int32>(Where.first), static_cast<int32>(Where.count), true);
		for (const FFurnitureLibrary::FPiece& Piece : Pieces)
		{
			UInstancedStaticMeshComponent*& Group = Groups.FindOrAdd({Piece.Mesh, Square(Where.base)});
			if (!Group) Group = AddGroup(Piece.Mesh, false);
			Remember(FurnitureOwners[I], Group, Group->AddInstance(Piece.Place), Piece.Place, false);
		}
	}
	for (const auto& [Place, Group] : Groups) Group->RegisterComponent();
}

void AOfficeActor::AddOutdoors()
{
	TMap<TTuple<UStaticMesh*, FIntPoint, FLinearColor>, UInstancedStaticMeshComponent*> Groups;
	TMap<FString, int32> Numbers;
	for (const ModelPlace& Where : Map.outdoors)
		for (const FOutdoorLibrary::FPiece& Piece : FOutdoorLibrary::Pieces(Where, Numbers.FindOrAdd(UTF8_TO_TCHAR(Where.name.c_str()))++))
		{
			const FLinearColor Color = Piece.Paint.Get(FLinearColor::White);
			UInstancedStaticMeshComponent*& Group = Groups.FindOrAdd({Piece.Mesh, Square(Where.base), Color});
			if (!Group)
			{
				Group = AddGroup(Piece.Mesh, false);
				for (int32 Slot = 0; Piece.Paint && Slot < Piece.Mesh->GetStaticMaterials().Num(); ++Slot)
					if (UMaterialInterface* Paint = FOutdoorLibrary::Paint(*Piece.Mesh, Slot, Color, this)) Group->SetMaterial(Slot, Paint);
			}
			// The light that bounces on leaves costs a lot and is hardly seen.
			if (Where.name != "car") Group->bAffectDynamicIndirectLighting = Group->bAffectDistanceFieldLighting = false;
			Group->AddInstance(Piece.Place);
		}
	for (const auto& [Key, Group] : Groups) Group->RegisterComponent();
}

void AOfficeActor::AddNightLights()
{
	FSurfaceKey Key;
	Key.Light = Glow::Lamp;
	UInstancedStaticMeshComponent* Group = AddGroup(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/SM_Block.SM_Block")), false);
	Group->SetMaterial(0, Surfaces->Find(Key, true));
	Group->SetNumCustomDataFloats(6);
	Group->SetCastShadow(false);
	for (const Box& Block : Map.night_lights)
	{
		const int32 Number = Group->AddInstance(FTransform(FQuat::Identity, FUnits::Place((Block.min + Block.max) * 0.5f), FUnits::Size(Block.max - Block.min) / 100.0));
		const float Data[] = {Block.color.x, Block.color.y, Block.color.z, 0.5f, 0, 0};
		Group->SetCustomData(Number, MakeArrayView(Data));
	}
	Group->RegisterComponent();
	NightLights.Add(Group);
	for (const Vec3& Place : Map.street_lamps)
	{
		USpotLightComponent* Light = NewObject<USpotLightComponent>(this, NAME_None, RF_Transient);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeLocationAndRotation(FUnits::Place(Place), FRotator(-90, 0, 0));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(StreetLight);
		Light->SetAttenuationRadius(1600);
		Light->SetInnerConeAngle(20);
		Light->SetOuterConeAngle(68);
		Light->SetLightColor(FLinearColor(1, 0.72f, 0.42f));
		Light->SetCastShadows(false);
		Light->SetupAttachment(RootComponent);
		Light->RegisterComponent();
		NightLights.Add(Light);
	}
	for (USceneComponent* Light : NightLights) Light->SetVisibility(false);
}

void AOfficeActor::ShowNight(float Night)
{
	if (bNight == Night > LightsOn) return;
	bNight = !bNight;
	for (USceneComponent* Light : NightLights) Light->SetVisibility(bNight);
}

// The blocks that a model hides stop the bodies that fall.
void AOfficeActor::AddFurnitureWalls()
{
	UInstancedStaticMeshComponent* Group = AddGroup(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/SM_Block.SM_Block")), true);
	Group->SetVisibility(false);
	for (const auto* Blocks : {&Map.boxes, &Map.outside})
		for (const Box& Block : *Blocks)
		{
			if (!Block.hidden) continue;
			const FTransform Place(FQuat::Identity, FUnits::Place((Block.min + Block.max) * 0.5f), FUnits::Size(Block.max - Block.min) / 100.0);
			Remember(OwnerOf(Block), Group, Group->AddInstance(Place), Place, false);
		}
	Group->RegisterComponent();
}

// bStops: only the bodies that fall, the rules have their own walls.
UInstancedStaticMeshComponent* AOfficeActor::AddGroup(UStaticMesh* Mesh, bool bStops)
{
	UInstancedStaticMeshComponent* Group = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
	Group->SetStaticMesh(Mesh);
	Group->SetMobility(EComponentMobility::Static);
	if (bStops) Group->SetCollisionProfileName(TEXT("BlockAll"));
	else Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Group->SetupAttachment(RootComponent);
	Parts.Add(Group);
	return Group;
}

void AOfficeActor::AddLabels()
{
	for (const Label& Text : Map.labels)
	{
		UTextRenderComponent* Component = NewObject<UTextRenderComponent>(this, NAME_None, RF_Transient);
		Component->SetText(FText::FromString(UTF8_TO_TCHAR(Text.text.c_str())));
		Component->SetWorldSize(Text.size * 140);  // of a line; the capitals take about 70 % of it
		Component->SetHorizontalAlignment(EHTA_Center);
		Component->SetVerticalAlignment(EVRTA_TextCenter);
		Component->SetTextRenderColor(FUnits::Color(Text.color));
		Component->SetCastShadow(false);
		// Flat on the floor, its top away from the reader.
		const FVector Ahead = FUnits::Look(Text.yaw, 0).Vector();
		Component->SetRelativeLocationAndRotation(FUnits::Place(Text.position) + FVector(0, 0, 0.6), FRotationMatrix::MakeFromXZ(FVector::UpVector, Ahead).Rotator());
		Component->SetupAttachment(RootComponent);
		Component->RegisterComponent();
		Parts.Add(Component);
	}
}
