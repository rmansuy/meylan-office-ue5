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
constexpr double LongestCar = 460;
constexpr float SmallFir = 7;         // metres
constexpr double BetweenBushes = 45;
constexpr double BushAbove = 1.25;  // compared with the hedge: the top of a bush is thin
}

UStaticMesh* FOutdoorLibrary::Find(const TCHAR* Path)
{
	const FString Name = FPaths::GetBaseFilename(Path);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/%s.%s"), Path, *Name));
	if (!Mesh) UE_LOG(LogMeylan, Error, TEXT("%s is missing: run tools/make_assets.sh furniture trees vehicles"), Path);
	return Mesh;
}

TArray<FOutdoorLibrary::FPiece> FOutdoorLibrary::Pieces(const ModelPlace& Where, int32 Number)
{
	if (Where.name == "car") return Car(Where, Number);
	if (Where.name == "hedge") return Hedge(Where);
	if (Where.name == "bin") return Thing(Where, Find(TEXT("Furniture/bin/SM_bin")));
	if (Where.name == "street_lamp") return Thing(Where, Find(TEXT("Furniture/street_lamp/SM_street_lamp")));
	if (Where.name == "tree") return Tree(Where, Find(TEXT("Trees/leafy/SM_leafy")), Number);
	// From the tallest to the smallest, so that none is stretched too much.
	const TCHAR* Firs[] = {TEXT("Trees/fir/SM_fir_a"), TEXT("Trees/fir/SM_fir_b"), TEXT("Trees/fir/SM_fir_c")};
	if (Where.name == "fir") return Tree(Where, Find(Firs[Number % 2 + (Where.size.y < SmallFir)]), Number);
	return {};
}

TArray<FOutdoorLibrary::FPiece> FOutdoorLibrary::Car(const ModelPlace& Where, int32 Number)
{
	const TCHAR* Kinds[] = {TEXT("hatchback"), TEXT("suv"), TEXT("compact"), TEXT("wagon"), TEXT("minivan"), TEXT("sedan"), TEXT("offroad"),
							TEXT("compact"), TEXT("hatchback"), TEXT("pickup"), TEXT("sedan"), TEXT("sport"), TEXT("wagon"), TEXT(""), TEXT("coupe")};
	const FLinearColor Colors[] = {{0.72f, 0.73f, 0.74f}, {0.018f, 0.019f, 0.022f}, {0.20f, 0.21f, 0.23f}, {0.015f, 0.05f, 0.17f}, {0.72f, 0.73f, 0.74f}, {0.36f, 0.014f, 0.014f},
								   {0.42f, 0.44f, 0.46f}, {0.02f, 0.075f, 0.045f}, {0.05f, 0.17f, 0.27f}, {0.48f, 0.42f, 0.32f}, {0.62f, 0.25f, 0.015f}};
	// Two lists whose lengths share no divisor: a long time before the same car comes again.
	const FString Kind = Kinds[Number % UE_ARRAY_COUNT(Kinds)];
	if (Kind.IsEmpty()) return SportsCar(Where);
	UStaticMesh* Mesh = Find(*FString::Printf(TEXT("Cars/%s/SM_%s"), *Kind, *Kind));
	if (!Mesh) return {};
	// The front of a mesh looks to +X, its middle is on the ground at the origin.
	const FRotator Turned(0, 90 - FMath::RadiansToDegrees(Where.yaw), 0);
	const double Scale = FMath::Min(1.0, LongestCar / Mesh->GetBoundingBox().GetSize().X);
	return {{Mesh, FTransform(Turned, FUnits::Place(Where.base), FVector(Scale)), Colors[Number % UE_ARRAY_COUNT(Colors)]}};
}

TArray<FOutdoorLibrary::FPiece> FOutdoorLibrary::SportsCar(const ModelPlace& Where)
{
	// The front of a model looks east for the rules: along +Y here.
	const FQuat Turned = FRotator(0, 90 - FMath::RadiansToDegrees(Where.yaw), 0).Quaternion();
	const FTransform Whole(Turned, FUnits::Place(Where.base) - Turned.RotateVector(FVector(CarMiddle, 0, CarGround) * CarScale), FVector(CarScale));
	UStaticMesh* Body = Find(TEXT("Vehicles/SportsCar/SM_SportsCar"));
	UStaticMesh* Glass = Find(TEXT("Vehicles/SportsCar/SM_SportsCar_Glass"));
	UStaticMesh* Wheel = Find(TEXT("Vehicles/SportsCar/SM_SportsCar_Wheel"));
	if (!Body || !Glass || !Wheel) return {};

	TArray<FPiece> Made{{Body, Whole, FLinearColor(FUnits::Color(Where.color))}, {Glass, Whole}};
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

TArray<FOutdoorLibrary::FPiece> FOutdoorLibrary::Thing(const ModelPlace& Where, UStaticMesh* Mesh)
{
	if (!Mesh) return {};
	return {{Mesh, FTransform(FRotator::ZeroRotator, FUnits::Place(Where.base), FVector(Where.size.y * 100 / Mesh->GetBoundingBox().Max.Z))}};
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
	const FName Name = Mesh.GetStaticMaterials()[Slot].MaterialSlotName;
	if (Name != TEXT("MI_SportsCarBody") && Name != TEXT("body")) return nullptr;
	UMaterialInstanceDynamic* Painted = UMaterialInstanceDynamic::Create(Mesh.GetMaterial(Slot), Owner);
	Painted->SetVectorParameterValue(TEXT("Paint Tint"), Color);
	return Painted;
}
