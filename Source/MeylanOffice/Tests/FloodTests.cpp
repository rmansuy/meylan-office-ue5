// The water of the toilets.

#include "CoreMinimal.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Stage/FloodView.h"
#include "Stage/OfficeActor.h"
#include "Tests/TestStage.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFloodTest, "Meylan.Stage.Flood", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FFloodTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	const Flood Water(Office->GetLevel());
	UFloodView* View = NewObject<UFloodView>(Office);
	View->SetupAttachment(Office->GetRootComponent());
	View->RegisterComponent();
	const auto Reach = [&] {
		float Value = 0;
		if (const UMaterialInterface* Puddle = View->GetMaterial(0)) Puddle->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Reach")), Value);
		return Value;
	};
	View->Show(Flood(), 0);
	TestEqual(TEXT("nothing without toilets"), View->GetNumSections(), 0);
	View->Show(Water, 0);
	TestEqual(TEXT("the puddles and what runs down"), View->GetNumSections(), 2);
	for (int32 I = 0; I < 2; ++I)
	{
		TestNotNull(TEXT("has a material"), View->GetMaterial(I));
		TestTrue(TEXT("has a shape"), View->GetProcMeshSection(I)->ProcIndexBuffer.Num() > 0);
	}
	const float First = Reach();
	View->Show(Water, 100);
	TestTrue(TEXT("it spreads"), First > 0 && Reach() > First + 1);
	View->Show(Water, 0);
	TestEqual(TEXT("and starts again with the game"), Reach(), First);
	TestEqual(TEXT("it stops nobody"), View->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	return true;
}

#endif
