#include "Stage/FloodView.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "Stage/Units.h"

namespace
{
constexpr float Above = 0.004f;  // metres: the puddle over the floor
constexpr int32 Around = 36, Down = 8;
constexpr float Long = 0.240f, Wide = 0.195f;  // metres, from the middle of the bowl to its edge
constexpr float Tighter = 0.055f;  // it keeps close to the foot
constexpr float Bulge = 0.018f;  // how thick the water is on the edge
}

void UFloodView::AddFalls(const Flood& Water)
{
	TArray<FVector> Places, Normals;
	TArray<FVector2D> Ways;
	TArray<int32> Triangles;
	for (const Flood::Source& Source : Water.sources())
	{
		const Vec3 Bowl = Source.bowl();
		const Vec3 Ahead{FMath::Cos(Source.yaw), 0, -FMath::Sin(Source.yaw)}, Aside{-Ahead.z, 0, Ahead.x};
		const auto Add = [&](float Turn, float Larger, float Height, FVector2D Way, FVector Normal) {
			const Vec3 Place = Bowl + Ahead * (FMath::Cos(Turn) * (Long + Larger)) + Aside * (FMath::Sin(Turn) * (Wide + Larger));
			Normals.Add(Normal);
			Ways.Add(Way);
			return Places.Add(FUnits::Place({Place.x, Source.base.y + Height, Place.z}));
		};
		const float Tall = Bowl.y - Source.base.y;
		// The water in the bowl, a little over its edge.
		const int32 Middle = Places.Add(FUnits::Place(Bowl + Vec3{0, Bulge, 0}));
		Normals.Add(FVector::UpVector);
		Ways.Add(FVector2D(0, -2));
		const int32 Edge = Places.Num();
		for (int32 I = 0; I <= Around; ++I)
		{
			const float Turn = I * UE_TWO_PI / Around;
			Add(Turn, 0, Tall + Bulge, FVector2D(FMath::Cos(Turn) * Long, FMath::Sin(Turn) * Wide - 2), FVector::UpVector);
			if (I > 0) Triangles.Append({Middle, Edge + I - 1, Edge + I});
		}
		// Then down to the floor.
		const int32 First = Places.Num();
		for (int32 J = 0; J <= Down; ++J)
			for (int32 I = 0; I <= Around; ++I)
			{
				const float Turn = I * UE_TWO_PI / Around, Part = static_cast<float>(J) / Down;
				const Vec3 Out = Ahead * FMath::Cos(Turn) + Aside * FMath::Sin(Turn);
				Add(Turn, Part <= 1.0f / Down ? Bulge * Part * Down : Bulge - Tighter * FMath::Pow(Part, 0.7f), (Tall + Bulge) * (1 - Part), FVector2D(Turn * Long, Part * Tall), FUnits::Direction(Out));
				if (I == 0 || J == 0) continue;
				const int32 At = First + J * (Around + 1) + I, Over = At - Around - 1;
				Triangles.Append({Over - 1, Over, At, Over - 1, At, At - 1});
			}
	}
	CreateMeshSection(1, Places, Triangles, Normals, Ways, {}, {}, false);
	SetMaterial(1, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Fall.M_Fall")));
}

void UFloodView::Build(const Flood& Water)
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	bAffectDynamicIndirectLighting = bAffectDistanceFieldLighting = false;
	TArray<FVector> Places, Normals;
	TArray<FVector2D> Ways;
	const Flood::Mesh& Mesh = Water.mesh();
	for (std::size_t I = 0; I < Mesh.places.size(); ++I)
	{
		Places.Add(FUnits::Place(Mesh.places[I] + Vec3{0, Above, 0}));
		Normals.Add(FVector::UpVector);
		Ways.Add(FVector2D(Mesh.ways[I], 0));
	}
	CreateMeshSection(0, Places, TArray<int32>(Mesh.triangles.data(), static_cast<int32>(Mesh.triangles.size())), Normals, Ways, {}, {}, false);
	Puddle = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Puddle.M_Puddle")), this);
	SetMaterial(0, Puddle);
	AddFalls(Water);
}

void UFloodView::Show(const Flood& Water, float Elapsed)
{
	if (Water.sources().empty()) return;
	if (!Puddle) Build(Water);
	const float Reach = Flood::reach(Elapsed);
	if (FMath::IsNearlyEqual(Reach, Drawn, 0.001f)) return;
	Drawn = Reach;
	Puddle->SetScalarParameterValue(TEXT("Reach"), Reach);
}
