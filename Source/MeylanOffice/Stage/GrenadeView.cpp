#include "Stage/GrenadeView.h"

#include "Components/PointLightComponent.h"
#include "Stage/PartsView.h"
#include "Stage/Units.h"
#include "looks/grenade_model.h"

namespace
{
constexpr float Brightest = 90000, Reach = 1600;
constexpr float Lasts = 0.35f;  // seconds
}

void UGrenadeView::Make()
{
	Shells = NewObject<UPartsView>(GetOwner(), NAME_None, RF_Transient);
	Shells->SetupAttachment(this);
	Shells->RegisterComponent();
	Light = NewObject<UPointLightComponent>(GetOwner(), NAME_None, RF_Transient);
	Light->SetLightColor(FLinearColor(1.0f, 0.55f, 0.22f));
	Light->SetAttenuationRadius(Reach);
	Light->SetCastShadows(false);
	Light->SetupAttachment(this);
	Light->RegisterComponent();
}

void UGrenadeView::Show(const Grenades& Now, float Seconds, USurfaceLibrary& Surfaces)
{
	if (!Shells) Make();
	Shells->Show(GrenadeModel(Now).parts(), Surfaces);
	Strength = FMath::Max(0.0f, Strength - Seconds / Lasts);
	if (!Now.blasts().empty())
	{
		Strength = 1;
		Light->SetWorldLocation(FUnits::Place(Now.blasts().back() + Vec3{0, 0.5f, 0}));
	}
	Light->SetIntensity(Brightest * Strength * Strength);
}
