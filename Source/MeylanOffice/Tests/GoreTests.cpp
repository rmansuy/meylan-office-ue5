// The blood, the severed heads, and the axe in the hand of Lolo.

#include "CoreMinimal.h"
#include "Components/DecalComponent.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "Stage/BloodView.h"
#include "Stage/CharacterView.h"
#include "Stage/OfficeActor.h"
#include "Stage/PartsView.h"
#include "Tests/TestStage.h"
#include "game/mission.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
constexpr EAutomationTestFlags GoreFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

template <typename T>
T* AddView(AActor& Actor)
{
	T* Made = NewObject<T>(&Actor);
	Made->SetupAttachment(Actor.GetRootComponent());
	Made->RegisterComponent();
	return Made;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBloodTest, "Meylan.Stage.Blood", GoreFlags)
bool FBloodTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	Level Hall = Office->GetLevel();
	Hall.player_start = {4.8f, 0.05f, -3};  // in the entrance hall, where the hackers go by
	Hall.player_drop = 0;
	Hall.back_door.reset();
	Game Rules(Hall);
	Blood Spilt;
	bool bDown = false;
	for (int32 I = 0; I < 30 * 90 && Spilt.stains().size() < 12; ++I)
	{
		Controls Wanted;
		Wanted.take = WeaponKind::Shotgun;
		const Camera Eyes = Rules.camera();
		for (const Hacker& Who : Rules.mission()->hackers())
		{
			const Vec3 Way = Who.body.feet() + Vec3{0, 1.6f, 0} - Eyes.position;
			if (!Who.alive() || dot(Way, Way) > 25) continue;
			Wanted.turn = FMath::UnwindRadians(FMath::Atan2(Way.x, -Way.z) - Eyes.yaw);
			Wanted.look_up = -Eyes.pitch;
			Wanted.shoot = bDown = !bDown;
			break;
		}
		Rules.update(Wanted, 1.0f / 30);
		Spilt.follow(Rules, 1.0f / 30);
	}
	UBloodView* View = AddView<UBloodView>(*Office);
	View->Show(Spilt);
	TestTrue(TEXT("there is blood"), View->Count() >= 12);
	TestEqual(TEXT("each stain is shown"), View->Count(), static_cast<int32>(Spilt.stains().size()));
	TInlineComponentArray<UDecalComponent*> Decals(Office);
	bool bWall = false;
	for (const UDecalComponent* Decal : Decals)
	{
		TestNotNull(TEXT("it has a material"), Decal->GetDecalMaterial());
		if (FMath::Abs(Decal->GetForwardVector().Z) > 0.5) continue;
		bWall = true;
		TestTrue(TEXT("on a wall, it runs down"), Decal->GetUpVector().Z > 0.99);
	}
	TestTrue(TEXT("on the walls too"), bWall);
	View->Show(Blood());
	TestEqual(TEXT("and none in a new game"), View->Count(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBeheadedTest, "Meylan.Stage.HeadsComeOff", GoreFlags)
bool FBeheadedTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	const Mission Story(Office->GetLevel());
	const FName Head(TEXT("Bip01-Head"));
	for (int32 I = 0; I < static_cast<int32>(HackerKind::Count); ++I)
	{
		Hacker Who;
		Who.kind = static_cast<HackerKind>(I);
		Who.body = Story.lolo().body();
		UCharacterView* View = AddView<UCharacterView>(*Office);
		View->DressHacker(Who.kind, Office->GetSurfaces());
		Who.health = 1;
		View->Show(Who, 1.0f / 60);
		TestFalse(TEXT("they have a head"), View->IsBoneHiddenByName(Head));
		Who.health = 0;
		Who.headless = true;
		View->Show(Who, 1.0f / 60);
		View->Show(Who, 1.0f / 60);
		TestTrue(TEXT("then not any more"), View->IsBoneHiddenByName(Head));
		int32 OnNeck = 0;
		for (const USceneComponent* Worn : View->GetAttachChildren())
		{
			OnNeck += Worn->GetAttachSocketName() == FName(TEXT("Bip01-Neck"));
			if (Worn->GetAttachSocketName() == Head) TestFalse(TEXT("nor what was on it"), Worn->IsVisible());
		}
		TestEqual(TEXT("one wound"), OnNeck, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoloAxeTest, "Meylan.Stage.LoloHoldsTheAxe", GoreFlags)
bool FLoloAxeTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	Mission Story(Office->GetLevel());
	UCharacterView* View = AddView<UCharacterView>(*Office);
	View->DressLolo(Office->GetSurfaces());
	const UPartsView* Axe = nullptr;
	for (const USceneComponent* Held : View->GetAttachChildren())
		if (const UPartsView* Found = Cast<UPartsView>(Held)) Axe = Found;
	if (!TestNotNull(TEXT("there is an axe"), Axe)) return false;
	View->Show(Story.lolo(), false, 1.0f / 60);
	TestTrue(TEXT("not seen at the desk"), Axe->bHiddenInGame);
	for (int32 I = 0; I < 30 * 40 && !Story.lolo().has_axe(); ++I) Story.update(1.0f / 30);
	View->Show(Story.lolo(), false, 1.0f / 60);
	TestFalse(TEXT("then in the hand"), Axe->bHiddenInGame);
	TInlineComponentArray<UPrimitiveComponent*> Parts(Office);
	for (const UPrimitiveComponent* Part : Parts)
		if (Part == View || Part->IsAttachedTo(View)) TestFalse(TEXT("no blood on Lolo"), Part->bReceivesDecals);
	return true;
}

#endif
