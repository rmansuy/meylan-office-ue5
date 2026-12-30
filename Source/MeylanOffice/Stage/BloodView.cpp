#include "Stage/BloodView.h"

#include "Components/DecalComponent.h"
#include "Materials/MaterialInterface.h"
#include "Stage/Units.h"

namespace
{
constexpr double Depth = 9;  // centimetres, on both sides of the surface
}

void UBloodView::Place(UDecalComponent& Decal, const Blood::Stain& Stain) const
{
	const FVector Out = FUnits::Direction(Stain.out);
	const bool bFlat = FMath::Abs(Out.Z) > 0.5;
	// On a wall, it runs down; elsewhere, turned anyhow.
	const FVector Up = bFlat ? FVector(FMath::Cos(Stain.seed * UE_TWO_PI), FMath::Sin(Stain.seed * UE_TWO_PI), 0) : FVector::UpVector;
	Decal.SetWorldLocationAndRotation(FUnits::Place(Stain.place), FRotationMatrix::MakeFromXZ(-Out, Up).ToQuat());
	const double Size = Stain.shown() * 100;
	Decal.DecalSize = FVector(Depth, Size, Size);
	Decal.SetDecalColor(FLinearColor(Stain.seed, Stain.pool ? 1 : 0, Stain.run(), 1));
	Decal.MarkRenderStateDirty();
}

void UBloodView::Show(const Blood& Now)
{
	if (!Material) Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Blood.M_Blood"));
	const int32 Wanted = static_cast<int32>(Now.stains().size());
	while (Decals.Num() < Wanted)
	{
		UDecalComponent* Decal = NewObject<UDecalComponent>(GetOwner(), NAME_None, RF_Transient);
		Decal->SetDecalMaterial(Material);
		Decal->SetFadeScreenSize(0.002f);
		Decal->SetupAttachment(this);
		Decal->RegisterComponent();
		Decals.Add(Decal);
		Drawn.Add(FVector4f(-1, -1, -1, -1));
	}
	for (int32 I = 0; I < Wanted; ++I)
	{
		const Blood::Stain& Stain = Now.stains()[I];
		// In small steps: a stain that has dried costs nothing.
		const FVector4f Look(Stain.seed, FMath::RoundToFloat(Stain.shown() * 200), FMath::RoundToFloat(Stain.run() * 60), Stain.place.x + Stain.place.y * 3 + Stain.place.z * 7);
		if (I < Shown && Look == Drawn[I]) continue;
		Drawn[I] = Look;
		Place(*Decals[I], Stain);
		Decals[I]->SetVisibility(true);
	}
	for (int32 I = Wanted; I < Shown; ++I) Decals[I]->SetVisibility(false);
	Shown = Wanted;
}
