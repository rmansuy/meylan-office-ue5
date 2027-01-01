#include "Stage/BlockMesh.h"

#include <algorithm>
#include <cmath>

#include "ProceduralMeshComponent.h"
#include "Stage/ShapeGeometry.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"

namespace
{
// Outside of the picture: the surface keeps its own color.
const FVector2D NoPicture(-1, -1);

Vec3 Divided(Vec3 A, Vec3 B) { return {A.x / B.x, A.y / B.y, A.z / B.z}; }
Vec3 Times(Vec3 A, Vec3 B) { return {A.x * B.x, A.y * B.y, A.z * B.z}; }
}

int32 FBlockMesh::Grain(const Box& Block)
{
	const Vec3 Size = Block.max - Block.min;
	return Size.x >= Size.y && Size.x >= Size.z ? 0 : Size.y >= Size.z ? 1 : 2;
}

void FBlockMesh::Add(const Box& Block)
{
	const FSurfaceKey Key = FSurfaceKey::Of(Block);
	FSection& Section = Sections.FindOrAdd(Key);
	const Vec3 Size = Block.max - Block.min, Middle = (Block.min + Block.max) * 0.5f;
	const float Side = Grain(Block);

	// Round shapes are made along y: they stand along the side that gives them the roundest section.
	int32 Turn = 0;
	if (Block.shape == Shape::Cylinder || Block.shape == Shape::Tube || Block.shape == Shape::Cone)
	{
		const auto Flat = [](float A, float B) { return std::max(A, B) / std::min(A, B); };
		const float X = Flat(Size.y, Size.z), Y = Flat(Size.x, Size.z), Z = Flat(Size.x, Size.y);
		if (Y > std::min(X, Z) * 1.01f) Turn = X <= Z ? 1 : 2;
	}
	const auto Turned = [Turn](Vec3 V) { return Turn == 1 ? Vec3{V.y, V.z, V.x} : Turn == 2 ? Vec3{V.z, V.x, V.y} : V; };

	for (const ShapeGeometry::Corner& Corner : ShapeGeometry::corners(Block.shape, Block.bevel > 0))
	{
		Vec3 At = Turned(Corner.position), Normal = Turned(Corner.normal);
		if (Block.shape != Shape::Box && Block.shape != Shape::Round) Normal = normalize(Divided(Normal, Size));
		At = At + Divided(Corner.shift * Block.bevel, Size);

		FVector2D Picture = NoPicture;
		if (Key.HasPicture() && std::max(std::abs(Normal.x), std::abs(Normal.z)) > 0.9f)
		{
			// A screen or a poster is a thin box: its picture is on the two large sides.
			const Vec3 Right{Normal.z, 0, -Normal.x};
			const auto Along = [&](Vec3 D) { return std::abs(D.x) * Size.x + std::abs(D.y) * Size.y + std::abs(D.z) * Size.z; };
			if (Along(Right) > Along(Normal)) Picture = FVector2D(dot(At, Right) + 0.5, 0.5 - At.y);
		}
		Section.Places.Add(FUnits::Place(Middle + Times(At, Size)));
		Section.Normals.Add(FUnits::Direction(Normal));
		Section.Pictures.Add(Picture);
		Section.Looks.Add(FVector2D(Block.surface.roughness, Block.surface.metallic));
		Section.Grains.Add(FVector2D(Side, 0));
		Section.Colors.Add(FUnits::Color(Block.color));
	}
}

void FBlockMesh::Add(FSection& Section, const ModelVertex& Corner)
{
	Section.Places.Add(FUnits::Place(Corner.position));
	Section.Normals.Add(FUnits::Direction(Corner.normal));
	Section.Pictures.Add(NoPicture);
	Section.Looks.Add(FVector2D(Corner.surface.roughness, Corner.surface.metallic));
	Section.Grains.Add(FVector2D(0, 0));
	Section.Colors.Add(FUnits::Color(Corner.color));
}

void FBlockMesh::Add(const std::vector<ModelVertex>& Triangles)
{
	for (const ModelVertex& Corner : Triangles) Add(Sections.FindOrAdd(FSurfaceKey::Of(Corner.surface)), Corner);
}

void FBlockMesh::AddHead(const std::vector<HeadModel::Corner>& Triangles)
{
	FSurfaceKey Key;
	Key.bFace = true;
	FSection& Section = Sections.FindOrAdd(Key);
	for (const HeadModel::Corner& Corner : Triangles)
	{
		Add(Section, ModelVertex{Corner.position, Corner.normal, {1, 1, 1}, {0.75f, 0}});
		Section.Pictures.Last() = FVector2D(Corner.u, Corner.v);
	}
}

void FBlockMesh::AddShards(const std::vector<ModelVertex>& Triangles)
{
	FSurfaceKey Key;
	Key.bGlass = Key.bShard = true;
	for (const ModelVertex& Corner : Triangles) Add(Sections.FindOrAdd(Key), Corner);
}

void FBlockMesh::Show(UProceduralMeshComponent& Component, USurfaceLibrary& Surfaces) const
{
	Component.ClearAllMeshSections();
	int32 Number = 0;
	for (const auto& [Key, Section] : Sections)
	{
		TArray<int32> Order;
		Order.Reserve(Section.Places.Num());
		for (int32 I = 0; I < Section.Places.Num(); ++I) Order.Add(I);
		Component.CreateMeshSection(Number, Section.Places, Order, Section.Normals, Section.Pictures, Section.Looks, Section.Grains, {},
			Section.Colors, {}, false);
		Component.SetMaterial(Number++, Surfaces.Find(Key));
	}
}
