#include "Stage/RideView.h"

#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Stage/PartsView.h"
#include "Stage/RiderView.h"
#include "Stage/Units.h"
#include "looks/motorbike_model.h"

namespace
{
constexpr float HeadlightPower = 350;   // candelas
constexpr float HeadlightReach = 4500;  // centimetres
constexpr float FacesPower = 9;
}

void URideView::Make(USurfaceLibrary& Surfaces)
{
	const auto Add = [this]<typename T>(TObjectPtr<T>& Place, USceneComponent* On) {
		Place = NewObject<T>(GetOwner(), NAME_None, RF_Transient);
		Place->SetupAttachment(On);
		Place->RegisterComponent();
	};
	Add(Motorbike, this);
	Add(Seats, this);
	TObjectPtr<URiderView> Player, Lolo;
	Add(Player, Seats);
	Player->SitPlayer(Surfaces);
	Add(Lolo, Seats);
	Lolo->SitLolo(Surfaces);
	Add(Headlight, Seats);
	Headlight->SetMobility(EComponentMobility::Movable);
	Headlight->SetRelativeLocationAndRotation(FUnits::Place(MotorbikeModel::headlight()), FUnits::Look(0, -0.10f));
	Headlight->SetIntensityUnits(ELightUnits::Candelas);
	Headlight->SetIntensity(HeadlightPower);
	Headlight->SetAttenuationRadius(HeadlightReach);
	Headlight->SetInnerConeAngle(8);
	Headlight->SetOuterConeAngle(26);
	Headlight->SetLightColor(FLinearColor(1, 0.86f, 0.66f));
	// The moon is behind them: their faces would be black.
	TObjectPtr<UPointLightComponent> Faces;
	Add(Faces, Seats);
	Faces->SetMobility(EComponentMobility::Movable);
	Faces->SetRelativeLocation(FUnits::Place({1.6f, 2.0f, -2.2f}));
	Faces->SetIntensityUnits(ELightUnits::Candelas);
	Faces->SetIntensity(FacesPower);
	Faces->SetAttenuationRadius(600);
	Faces->SetCastShadows(false);
	Faces->SetLightColor(FLinearColor(0.75f, 0.86f, 1));
}

void URideView::Show(const Ride& Now, USurfaceLibrary& Surfaces)
{
	if (!Motorbike)
	{
		if (!Now.coming()) return;
		Make(Surfaces);  // while the words of the victory are read: it takes a moment
	}
	Motorbike->Show(Now.on() ? MotorbikeModel(Now).parts() : std::vector<MotorbikeModel::Part>(), Surfaces);
	Seats->SetWorldTransform(FUnits::Transform(MotorbikeModel::place(Now)));
	Seats->SetVisibility(Now.on(), true);
}
