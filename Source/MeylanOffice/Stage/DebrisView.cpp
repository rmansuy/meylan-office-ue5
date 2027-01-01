#include "Stage/DebrisView.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"

namespace
{
constexpr int32 Numbers = 6;
const TCHAR* Block = TEXT("/Game/Meshes/SM_Block.SM_Block");
const TCHAR* Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
const TCHAR* Plane = TEXT("/Engine/BasicShapes/Plane.Plane");
}

UInstancedStaticMeshComponent* UDebrisView::AddKind(const TCHAR* Mesh, UMaterialInterface* Material)
{
	UInstancedStaticMeshComponent* Kind = NewObject<UInstancedStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Kind->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
	Kind->SetMaterial(0, Material);
	Kind->SetNumCustomDataFloats(Numbers);
	Kind->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Kind->SetCastShadow(false);
	Kind->bAffectDynamicIndirectLighting = false;
	Kind->SetupAttachment(this);
	Kind->RegisterComponent();
	return Kind;
}

void UDebrisView::Make(USurfaceLibrary& Surfaces)
{
	FSurfaceKey Plain, Spark, Glass;
	Spark.Light = Glow::Lamp;
	Glass.bGlass = Glass.bShard = true;
	const auto Load = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, Name); };
	for (int32 I = 0; I < static_cast<int32>(Debris::Look::Count); ++I)
		switch (static_cast<Debris::Look>(I))
		{
		case Debris::Look::Tracer:
		case Debris::Look::Spark: Kinds.Add(AddKind(Block, Surfaces.Find(Spark, true))); break;
		case Debris::Look::Drop:
		case Debris::Look::Flesh: Kinds.Add(AddKind(TEXT("/Engine/BasicShapes/Sphere.Sphere"), Surfaces.Find(Plain, true))); break;
		case Debris::Look::Shard: Kinds.Add(AddKind(TEXT("/Engine/BasicShapes/Cube.Cube"), Surfaces.Find(Glass, true))); break;
		case Debris::Look::Case:
		case Debris::Look::Shell: Kinds.Add(AddKind(Cylinder, Surfaces.Find(Plain, true))); break;
		case Debris::Look::Puff: Kinds.Add(AddKind(Plane, Load(TEXT("/Game/Materials/M_Puff.M_Puff")))); break;
		case Debris::Look::Fire: Kinds.Add(AddKind(Plane, Load(TEXT("/Game/Materials/M_Fire.M_Fire")))); break;
		default: Kinds.Add(AddKind(Block, Surfaces.Find(Plain, true)));
		}
	MarkMeshes = AddKind(Plane, Load(TEXT("/Game/Materials/M_Mark.M_Mark")));
}

void UDebrisView::Fill(UInstancedStaticMeshComponent& Kind, const FGroup& Group)
{
	const int32 Wanted = Group.Places.Num();
	if (Wanted == 0)
	{
		if (Kind.GetInstanceCount() > 0) Kind.ClearInstances();
		return;
	}
	while (Kind.GetInstanceCount() > Wanted) Kind.RemoveInstance(Kind.GetInstanceCount() - 1);
	if (Kind.GetInstanceCount() < Wanted)
	{
		TArray<FTransform> More(Group.Places.GetData() + Kind.GetInstanceCount(), Wanted - Kind.GetInstanceCount());
		Kind.AddInstances(More, false, true);
	}
	for (int32 I = 0; I < Wanted; ++I) Kind.SetCustomData(I, MakeArrayView(Group.Data.GetData() + I * Numbers, Numbers));
	Kind.BatchUpdateInstancesTransforms(0, Group.Places, true, true, true);
}

void UDebrisView::Show(const Debris& Flying, const std::vector<Hit>& Marks, Vec3 Eyes, USurfaceLibrary& Surfaces)
{
	if (Kinds.IsEmpty()) Make(Surfaces);
	TArray<FGroup> Groups;
	Groups.SetNum(Kinds.Num());
	const FVector From = FUnits::Place(Eyes);
	for (const Debris::Piece& Piece : Flying.pieces())
	{
		FGroup& Group = Groups[static_cast<int32>(Piece.look)];
		FTransform Place = FUnits::Transform(Piece.turned());
		Group.Data.Append({Piece.color.x, Piece.color.y, Piece.color.z});
		const bool bFire = Piece.look == Debris::Look::Fire;
		if (Piece.look == Debris::Look::Puff || bFire)
		{
			const FQuat Facing = FRotationMatrix::MakeFromZ(From - Place.GetLocation()).ToQuat();
			Place.SetRotation(Facing * FQuat(FVector::UpVector, Piece.angle));
			const float Young = bFire ? 1 : FMath::Clamp(Piece.age * 12, 0.0f, 1.0f), Left = 1 - Piece.age / Piece.life;
			Group.Data.Append({Young * Left * Left, Piece.angle, 0});
		}
		else
		{
			const bool bCase = Piece.look == Debris::Look::Case;
			Group.Data.Append({bCase ? 0.28f : Piece.look == Debris::Look::Drop || Piece.look == Debris::Look::Flesh ? 0.18f : 0.7f, bCase ? 0.9f : 0.0f, 1});
		}
		Place.SetScale3D(FUnits::Size(Piece.drawn()).ComponentMax(FVector(0.01)) / 100.0);
		Group.Places.Add(Place);
	}
	for (int32 I = 0; I < Kinds.Num(); ++I) Fill(*Kinds[I], Groups[I]);

	const int32 Now = static_cast<int32>(Marks.size());
	const FVector Last = Marks.empty() ? FVector::ZeroVector : FUnits::Place(Marks.back().place);
	if (Now == MarksShown && Last == LastMark) return;
	MarksShown = Now;
	LastMark = Last;
	FGroup Group;
	for (const Hit& Mark : Marks)
	{
		// Each one has its own shape and size, from its place.
		const double Turn = FMath::Frac(FMath::Abs(Mark.place.x * 7.3 + Mark.place.y * 13.7 + Mark.place.z * 5.9)) * UE_TWO_PI;
		const FQuat Facing = FRotationMatrix::MakeFromZ(FUnits::Direction(Mark.out)).ToQuat() * FQuat(FVector::UpVector, Turn);
		const double Size = Mark.kind == HitKind::Metal ? 0.055 : 0.085 + 0.004 * Turn;
		Group.Places.Add(FTransform(Facing, FUnits::Place(Mark.place) + FUnits::Direction(Mark.out) * 0.3, FVector(Size)));
		Group.Data.Append({Mark.color.x, Mark.color.y, Mark.color.z, static_cast<float>(Turn), Mark.kind == HitKind::Metal ? 1.0f : 0.0f, 0});
	}
	Fill(*MarkMeshes, Group);
}

int32 UDebrisView::Count(Debris::Look Look) const { return Kinds.IsEmpty() ? 0 : Kinds[static_cast<int32>(Look)]->GetInstanceCount(); }

int32 UDebrisView::CountMarks() const { return MarkMeshes ? MarkMeshes->GetInstanceCount() : 0; }
