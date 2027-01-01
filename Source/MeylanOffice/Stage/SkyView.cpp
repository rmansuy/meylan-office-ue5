#include "Stage/SkyView.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Stage/Units.h"

namespace
{
constexpr float Finest = 0.003f;        // of the night: when the sun moves, all its shadows are made again
constexpr float MoonLight = 0.8f;       // the sun has 8
constexpr float MoonSize = 1.6f;        // degrees: three times the real one
constexpr float SkyRadius = 2000000;    // centimetres, behind the mountains
}

void USkyView::Make()
{
	for (const ADirectionalLight* Found : TActorRange<ADirectionalLight>(GetWorld())) Sun = Cast<UDirectionalLightComponent>(Found->GetLightComponent());
	if (Sun) Sun->SetForwardShadingPriority(1);
	Moon = NewObject<UDirectionalLightComponent>(GetOwner(), NAME_None, RF_Transient);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	Moon->SetLightColor(FLinearColor(0.62f, 0.76f, 1.0f));
	Moon->SetLightSourceAngle(MoonSize);
	Moon->SetAtmosphereSunDiskColorScale(FLinearColor(3, 3, 3));
	Moon->SetForwardShadingPriority(0);
	Moon->SetIntensity(0);
	Moon->SetupAttachment(this);
	Moon->RegisterComponent();

	Stars = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Stars->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Twinkling = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Stars.M_Stars")), this);
	Stars->SetMaterial(0, Twinkling);
	Stars->SetWorldScale3D(FVector(SkyRadius / 50));
	Stars->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stars->SetCastShadow(false);
	Stars->bAffectDynamicIndirectLighting = Stars->bAffectDistanceFieldLighting = false;
	Stars->SetupAttachment(this);
	Stars->RegisterComponent();
}

void USkyView::Show(const Daylight& Now)
{
	if (!Stars) Make();
	if (Shown >= 0 && FMath::Abs(Now.night() - Shown) < Finest) return;
	Shown = Now.night();
	if (Sun) Sun->SetWorldRotation(FRotationMatrix::MakeFromX(-FUnits::Direction(Now.to_sun())).Rotator());
	Moon->SetWorldRotation(FRotationMatrix::MakeFromX(-FUnits::Direction(Now.to_moon())).Rotator());
	Moon->SetIntensity(MoonLight * Now.moon());
	Moon->SetVisibility(Now.moon() > 0);
	if (Sun)
	{
		// Under the horizon it only colors the sky: its shadows would cost a lot for nothing.
		Sun->SetVisibility(Now.to_sun().y > -0.3f);
		Sun->SetCastShadows(Now.to_sun().y > -0.06f);
	}
	Stars->SetVisibility(Now.stars() > 0);
	Twinkling->SetScalarParameterValue(TEXT("Night"), Now.stars());
}
