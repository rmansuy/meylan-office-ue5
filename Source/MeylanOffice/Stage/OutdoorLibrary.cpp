#include "Stage/OutdoorLibrary.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeylanOffice.h"
#include "Stage/Units.h"
#include "game/level.h"

namespace
{
// The car, in its own axes: its front looks to +X.
constexpr double WheelsFront = 135, WheelsBack = -129.2, WheelsAside = 90, WheelsHeight = 25.5;  // their middles
constexpr double CarGround = -13.5;  // height of the road
constexpr double CarMiddle = 12;     // along the car
constexpr double CarScale = 0.92;    // to stand between the lines of the car park
constexpr float SmallFir = 7;         // metres
constexpr double BetweenBushes = 45;
constexpr double BushAbove = 1.25;  // compared with the hedge: the top of a bush is thin
}

UStaticMesh* FOutdoorLibrary::Find(const TCHAR* Path)
{
	const FString Name = FPaths::GetBaseFilename(Path);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/%s.%s"), Path, *Name));
	if (!Mesh) UE_LOG(LogMeylan, Error, TEXT("%s is missing: run tools/make_assets.sh trees vehicles"), Path);
	return Mesh;
}

TArray<FOutdoorLibrary::FPiece> FOutdoorLibrary::Pieces(const ModelPlace& Where, int32 Number)
{
	if (Where.name == "car") return Car(Where);
	if (Where.name == "hedge") return Hedge(Where);
	if (Where.name == "tree") return Tree(Where, Find(TEXT("Trees/leafy/SM_leafy")), Number);
	// From the tallest to the smallest, so that none is stretched too much.
	const TCHAR* Firs[] = {TEXT("Trees/fir/SM_fir_a"), TEXT("Trees/fir/SM_fir_b"), TEXT("Trees/fir/SM_fir_c")};
	if (Where.name == "fir") return Tree(Where, Find(Firs[Number % 2 + (Where.size.y < SmallFir)]), Number);
	return {};
}

TArray<FOutdoorLibrary::FPiece> FOutdoorLibrary::Car(const ModelPlace& Where)
{
	// The front of a model looks east for the rules: along +Y here.
	const FQuat Turned = FRotator(0, 90 - FMath::RadiansToDegrees(Where.yaw), 0).Quaternion();
	const FTransform Whole(Turned, FUnits::Place(Where.base) - Turned.RotateVector(FVector(CarMiddle, 0, CarGround) * CarScale), FVector(CarScale));
	UStaticMesh* Body = Find(TEXT("Vehicles/SportsCar/SM_SportsCar"));
	UStaticMesh* Glass = Find(TEXT("Vehicles/SportsCar/SM_SportsCar_Glass"));
	UStaticMesh* Wheel = Find(TEXT("Vehicles/SportsCar/SM_SportsCar_Wheel"));
	if (!Body || !Glass || !Wheel) return {};

	TArray<FPiece> Made{{Body, Whole, true}, {Glass, Whole}};
	for (const double Along : {WheelsFront, WheelsBack})
		for (const double Side : {-1.0, 1.0})
			Made.Add({Wheel, FTransform(FRotator(0, Side > 0 ? 180 : 0, 0), FVector(Along, Side * WheelsAside, WheelsHeight)) * Whole});
	return Made;
}

TArray<FOutdoorLibrary::FPiece> FOutdoorLibrary::Tree(const ModelPlace& Where, UStaticMesh* Mesh, int32 Number)
{
	if (!Mesh) return {};
	// The foot of the trunk is at the origin of the mesh.
	const double Scale = Where.size.y * 100 / Mesh->GetBoundingBox().Max.Z;
	return {{Mesh, FTransform(FRotator(0, Number * 77 % 360, 0), FUnits::Place(Where.base), FVector(Scale))}};
}

TArray<FOutdoorLibrary::FPiece> FOutdoorLibrary::Hedge(const ModelPlace& Where)
{
	UStaticMesh* Bushes[] = {Find(TEXT("Trees/bush/SM_bush_a")), Find(TEXT("Trees/bush/SM_bush_b"))};
	if (!Bushes[0] || !Bushes[1]) return {};
	const FVector Size = FUnits::Size(Where.size);
	const bool bAlongX = Size.X > Size.Y;
	const double Long = bAlongX ? Size.X : Size.Y;
	const int32 Count = FMath::Max(1, FMath::RoundToInt32(Long / BetweenBushes));
	TArray<FPiece> Made;
	for (int32 I = 0; I < Count; ++I)
	{
		UStaticMesh* Bush = Bushes[I % 2];
		const double Along = ((I + 0.5) / Count - 0.5) * Long;
		const double Scale = Size.Z * BushAbove * (0.9 + 0.05 * (I * 7 % 5)) / Bush->GetBoundingBox().Max.Z;
		Made.Add({Bush, FTransform(FRotator(0, I * 137 % 360, 0), FUnits::Place(Where.base) + (bAlongX ? FVector(Along, 0, 0) : FVector(0, Along, 0)), FVector(Scale))});
	}
	return Made;
}

UMaterialInterface* FOutdoorLibrary::Paint(const UStaticMesh& Mesh, int32 Slot, FLinearColor Color, UObject* Owner)
{
	if (Mesh.GetStaticMaterials()[Slot].MaterialSlotName != TEXT("MI_SportsCarBody")) return nullptr;
	UMaterialInstanceDynamic* Painted = UMaterialInstanceDynamic::Create(Mesh.GetMaterial(Slot), Owner);
	Painted->SetVectorParameterValue(TEXT("Paint Tint"), Color);
	return Painted;
}
