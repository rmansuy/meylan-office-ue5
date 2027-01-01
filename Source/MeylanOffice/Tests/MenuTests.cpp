#include "Misc/AutomationTest.h"

#include "Stage/MenuDesk.h"
#include "Stage/MenuView.h"
#include "looks/title_view.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuPlacesTest, "Meylan.Stage.MenuPlaces", Flags)
bool FMenuPlacesTest::RunTest(const FString&)
{
	for (const FVector2D Screen : {FVector2D(1600, 900), FVector2D(1280, 720), FVector2D(1024, 768), FVector2D(3440, 1440)})
		for (const Menu::Page Page : {Menu::Page::Title, Menu::Page::Pause, Menu::Page::Options})
		{
			Menu Shown;
			Shown.open(Page);
			const int32 Count = static_cast<int32>(Shown.lines().size());
			for (int32 I = 0; I < Count; ++I)
			{
				const FBox2D Place = FMenuView::LinePlace(I, Shown, Screen);
				TestEqual(TEXT("the mouse finds the line"), FMenuView::LineAt(Place.GetCenter(), Shown, Screen), I);
				TestTrue(TEXT("the line is on the screen"), Place.Min.X >= 0 && Place.Min.Y >= 0 && Place.Max.X <= Screen.X && Place.Max.Y <= Screen.Y * 0.93);
				const FBox2D Bar = FMenuView::BarPlace(I, Shown, Screen);
				TestTrue(TEXT("its bar is inside"), Place.IsInside(Bar.Min) && Place.IsInside(Bar.Max));
				TestEqual(TEXT("the middle of the bar"), FMenuView::PartAt(Bar.GetCenter(), I, Shown, Screen), 0.5f, 0.001f);
				TestEqual(TEXT("before the bar"), FMenuView::PartAt(Place.Min, I, Shown, Screen), 0.0f);
				TestEqual(TEXT("after it"), FMenuView::PartAt(Place.Max, I, Shown, Screen), 1.0f);
			}
			TestEqual(TEXT("nothing elsewhere"), FMenuView::LineAt(FVector2D(Screen.X - 2, 2), Shown, Screen), -1);
		}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuImageTest, "Meylan.Stage.MenuImage", Flags)
bool FMenuImageTest::RunTest(const FString&)
{
	TestEqual(TEXT("all the lines"), UMenuDesk::ScreenPercentage(0, 1440), 100.0f);
	TestEqual(TEXT("as many as the window"), UMenuDesk::ScreenPercentage(900, 900), 100.0f);
	TestEqual(TEXT("never more"), UMenuDesk::ScreenPercentage(1080, 900), 100.0f);
	TestEqual(TEXT("fewer in a big window"), UMenuDesk::ScreenPercentage(720, 1440), 50.0f);
	TestEqual(TEXT("no window yet"), UMenuDesk::ScreenPercentage(720, 0), 100.0f);
	for (float Seconds = 0; Seconds < 210; Seconds += 5)
	{
		const Camera Eyes = TitleView::camera(Seconds);
		const Vec3 Way = Eyes.forward(), Middle = Vec3{0, 5, 0} - Eyes.position;
		TestTrue(TEXT("the first screen shows the building from above"), Eyes.position.y > 15 && dot(Way, normalize(Middle)) > 0.97f);
	}
	return true;
}

#endif
