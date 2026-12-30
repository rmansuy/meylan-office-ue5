#include "Stage/PartsView.h"

#include "ProceduralMeshComponent.h"
#include "Stage/BlockMesh.h"
#include "Stage/Units.h"

void UPartsView::ShowPart(int32 Number, const Mat4& Placement, const std::vector<Box>& Blocks, USurfaceLibrary& Surfaces)
{
	if (Number == Meshes.Num())
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(GetOwner(), NAME_None, RF_Transient);
		Mesh->SetupAttachment(this);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(bShadows);
		Mesh->RegisterComponent();
		Meshes.Add(Mesh);
		Fingerprints.Add(0);
	}
	UProceduralMeshComponent& Mesh = *Meshes[Number];
	if (const uint32 Now = Fingerprint(Blocks); Now != Fingerprints[Number])
	{
		FBlockMesh Triangles;
		for (const Box& Block : Blocks) Triangles.Add(Block);
		Triangles.Show(Mesh, Surfaces);
		Fingerprints[Number] = Now;
	}
	Mesh.SetRelativeTransform(FUnits::Transform(Placement));
	Mesh.SetVisibility(true);
}

void UPartsView::HideFrom(int32 Number)
{
	for (; Number < Meshes.Num(); ++Number) Meshes[Number]->SetVisibility(false);
}

uint32 UPartsView::Fingerprint(const std::vector<Box>& Blocks)
{
	uint32 Sum = 1;
	for (const Box& Block : Blocks)
	{
		for (const Vec3& V : {Block.min, Block.max, Block.color}) Sum = FCrc::MemCrc32(&V, sizeof V, Sum);
		Sum = HashCombine(Sum, GetTypeHash(FSurfaceKey::Of(Block)) ^ static_cast<uint32>(Block.shape) << 24);
	}
	return Sum;
}
