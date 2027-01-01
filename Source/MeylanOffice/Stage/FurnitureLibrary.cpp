#include "Stage/FurnitureLibrary.h"

#include "Engine/StaticMesh.h"
#include "MeylanOffice.h"
#include "Stage/Units.h"
#include "game/level.h"

namespace
{
enum class EFit
{
	Fill,     // stretched to fill the room: other things stand on it, or touch it
	Repeat,   // the same, side by side when the room is wide
	Natural,  // keeps its proportions
	Plant,    // too, around its pot, and turned in its own way
};

struct FLook
{
	const char* Name;   // for the rules
	const TCHAR* Mesh;  // in /Game/Furniture
	float Turn;         // degrees, to have its front along +Y
	EFit Fit;
	float Height;       // Natural and Plant: compared with the room
};

const FLook Looks[] = {
	{"desk", TEXT("desk"), 0, EFit::Fill, 1},
	{"table", TEXT("table"), 0, EFit::Repeat, 1},
	{"tableCoffee", TEXT("table_coffee"), 90, EFit::Fill, 1},
	{"loungeSofa", TEXT("sofa"), 0, EFit::Fill, 1},
	{"bookcaseClosedDoors", TEXT("shelves"), 90, EFit::Fill, 1},
	{"chairDesk", TEXT("chair_desk"), 180, EFit::Natural, 1.1f},
	{"chairCushion", TEXT("chair_cushion"), 0, EFit::Natural, 1.05f},
	{"toilet", TEXT("toilet"), 0, EFit::Fill, 1},
	{"bathroomSink", TEXT("sink"), 0, EFit::Fill, 1},
	{"drawers", TEXT("drawers"), 0, EFit::Fill, 1},
	{"monitor", TEXT("monitor"), 0, EFit::Fill, 1},
	{"tv", TEXT("tv"), 0, EFit::Fill, 1},
	{"serverRack", TEXT("rack"), 0, EFit::Fill, 1},
	{"clock", TEXT("clock"), 0, EFit::Fill, 1},
	{"camera", TEXT("camera"), 0, EFit::Fill, 1},
	{"extinguisher", TEXT("extinguisher"), 0, EFit::Natural, 1},
	{"stationery", TEXT("stationery"), 0, EFit::Natural, 1},
	{"pottedPlant", TEXT("plant_tall"), 0, EFit::Plant, 1},
	{"pottedPlant", TEXT("plant_low"), 0, EFit::Plant, 0.5f},
};
}

TArray<FFurnitureLibrary::FPiece> FFurnitureLibrary::Pieces(const ModelPlace& Where, int32 Number)
{
	TArray<const FLook*, TInlineAllocator<2>> Known;
	for (const FLook& Look : Looks)
		if (Where.name == Look.Name) Known.Add(&Look);
	if (Known.IsEmpty()) return {};
	const FLook& Look = *Known[Number % Known.Num()];
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Furniture/%s/SM_%s.SM_%s"), Look.Mesh, Look.Mesh, Look.Mesh));
	if (!Mesh)
	{
		UE_LOG(LogMeylan, Error, TEXT("The furniture %s is missing: run tools/make_assets.sh furniture"), Look.Mesh);
		return {};
	}

	const FBox Bounds = Mesh->GetBoundingBox();
	const bool bSideways = FMath::IsNearlyEqual(FMath::Abs(Look.Turn), 90);
	// The room in the axes of the mesh: the front of a model looks east for the rules, along +Y here.
	double Width = Where.size.z * 100, Depth = Where.size.x * 100;
	const double High = Where.size.y * 100, MeshWidth = bSideways ? Bounds.GetSize().Y : Bounds.GetSize().X;
	const int32 Copies = Look.Fit == EFit::Repeat ? FMath::Max(1, FMath::RoundToInt(Width / MeshWidth)) : 1;
	Width /= Copies;
	FVector Scale(FMath::Max(High * Look.Height / Bounds.GetSize().Z, 0.01));
	if (Look.Fit == EFit::Fill || Look.Fit == EFit::Repeat) Scale = FVector(bSideways ? Depth : Width, bSideways ? Width : Depth, High) / Bounds.GetSize();

	float Yaw = -FMath::RadiansToDegrees(Where.yaw);
	const FQuat Room = FRotator(0, Yaw, 0).Quaternion();
	if (Look.Fit == EFit::Plant) Yaw += Number * 77;
	const FQuat Turned = FRotator(0, Yaw + Look.Turn, 0).Quaternion();
	const FVector Middle = Look.Fit == EFit::Plant ? FVector::ZeroVector : Bounds.GetCenter();
	const FVector Foot(Middle.X, Middle.Y, Bounds.Min.Z);

	TArray<FPiece> Made;
	for (int32 I = 0; I < Copies; ++I)
	{
		const FVector Aside = Room.RotateVector(FVector((I - (Copies - 1) * 0.5) * Width, 0, 0));
		Made.Add({Mesh, FTransform(Turned, FUnits::Place(Where.base) + Aside - Turned.RotateVector(Foot * Scale), Scale)});
	}
	return Made;
}
