#include "Stage/PartsView.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "MeylanOffice.h"
#include "ProceduralMeshComponent.h"
#include "Stage/BlockMesh.h"
#include "Stage/Units.h"

void UPartsView::ShowPart(int32 Number, const Mat4& Placement, const std::vector<Box>& Blocks, const std::vector<ModelVertex>* List, USurfaceLibrary& Surfaces)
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
		Lists.Add(nullptr);
	}
	UProceduralMeshComponent& Mesh = *Meshes[Number];
	if (const uint32 Now = Fingerprint(Blocks); Now != Fingerprints[Number] || List != Lists[Number])
	{
		FBlockMesh Triangles;
		for (const Box& Block : Blocks) Triangles.Add(Block);
		if (List) Triangles.Add(*List);
		Triangles.Show(Mesh, Surfaces);
		Fingerprints[Number] = Now;
		Lists[Number] = List;
	}
	Mesh.SetRelativeTransform(FUnits::Transform(Placement));
	Mesh.SetVisibility(true);
}

void UPartsView::Show(const std::vector<MeshPart>& Parts)
{
	int32 Number = 0;
	for (const MeshPart& Part : Parts)
	{
		if (Number == Models.Num())
		{
			UStaticMeshComponent* Model = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
			Model->SetupAttachment(this);
			Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Model->SetCastShadow(bShadows);
			Model->SetReceivesDecals(bShadows);  // the blood of the walls is not for what is in front of the eyes
			Model->RegisterComponent();
			Models.Add(Model);
			Names.Add(nullptr);
		}
		UStaticMeshComponent& Model = *Models[Number];
		if (Names[Number] != Part.mesh)
		{
			const FString Path(Part.mesh);
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Arsenal/%s.%s"), *Path, *FPaths::GetBaseFilename(Path)));
			if (!Mesh) UE_LOG(LogMeylan, Error, TEXT("%s is missing: run tools/make_assets.sh weapon"), *Path);
			Model.SetStaticMesh(Mesh);
			Names[Number] = Part.mesh;
		}
		Model.SetRelativeTransform(FUnits::Transform(Part.placement));
		Model.SetVisibility(true);
		++Number;
	}
	for (; Number < Models.Num(); ++Number) Models[Number]->SetVisibility(false);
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
