#include "Misc/AutomationTest.h"

#include <vector>

#include "ProceduralMeshComponent.h"
#include "Stage/BlockMesh.h"
#include "Stage/MissionHud.h"
#include "Stage/ShapeGeometry.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/Units.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

Box Block(Vec3 Min, Vec3 Max)
{
	Box Made;
	Made.min = Min;
	Made.max = Max;
	return Made;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitsTest, "Meylan.Geometry.Units", Flags)
bool FUnitsTest::RunTest(const FString&)
{
	TestEqual(TEXT("north, east and up"), FUnits::Place({1, 2, -3}), FVector(300, 100, 200));
	TestEqual(TEXT("a size has no sign"), FUnits::Size({1, 2, 3}), FVector(300, 100, 200));
	TestEqual(TEXT("a direction keeps its length"), FUnits::Direction({0, 0, -1}), FVector(1, 0, 0));
	for (float Yaw : {0.0f, 1.0f, -2.5f})
		for (float Pitch : {0.0f, 0.4f, -0.9f})
		{
			const Camera Eyes{{}, Yaw, Pitch};
			TestEqual(TEXT("both spaces look the same way"), FUnits::Look(Yaw, Pitch).Vector(), FUnits::Direction(Eyes.forward()), 1e-4f);
		}
	const FColor Color = FUnits::Color({1, 0.5f, -3});
	TestTrue(TEXT("a color stays between 0 and 255"), Color == FColor(255, 128, 0));

	// The same point, moved by the matrix of the rules and by the transform of Unreal.
	const Mat4 Matrix = translation({1, 2, 3}) * rotation_y(0.7f) * rotation_x(0.3f) * scaling(0.8f, 0.8f, 0.8f);
	const Vec3 P{0.2f, 1.5f, -0.4f};
	Vec3 Moved;
	for (int32 I = 0; I < 3; ++I) Moved[I] = Matrix.m[I] * P.x + Matrix.m[4 + I] * P.y + Matrix.m[8 + I] * P.z + Matrix.m[12 + I];
	TestEqual(TEXT("a transform moves like its matrix"), FUnits::Transform(Matrix).TransformPosition(FUnits::Place(P)), FUnits::Place(Moved), 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShapesTest, "Meylan.Geometry.Shapes", Flags)
bool FShapesTest::RunTest(const FString&)
{
	for (int32 I = 0; I < static_cast<int32>(Shape::Count); ++I)
	{
		const auto& Corners = ShapeGeometry::corners(static_cast<Shape>(I));
		TestTrue(TEXT("a shape is made of triangles"), !Corners.empty() && Corners.size() % 3 == 0);
		int32 Bad = 0;
		for (std::size_t C = 0; C + 2 < Corners.size(); C += 3)
		{
			for (std::size_t K = C; K < C + 3; ++K)
			{
				Bad += FMath::Abs(dot(Corners[K].normal, Corners[K].normal) - 1) > 1e-3f;
				for (int32 Axis = 0; Axis < 3; ++Axis) Bad += FMath::Abs(Corners[K].position[Axis]) > 0.5001f;
			}
		}
		TestEqual(TEXT("it stays in its cube, with normals of length 1"), Bad, 0);
	}
	TestTrue(TEXT("a bevel adds triangles"), ShapeGeometry::corners(Shape::Box, true).size() > ShapeGeometry::corners(Shape::Box).size());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfaceKeyTest, "Meylan.Geometry.SurfaceKey", Flags)
bool FSurfaceKeyTest::RunTest(const FString&)
{
	Box Wall, Other;
	Other.color = {1, 0, 0};
	Other.surface.roughness = 0.1f;
	TestTrue(TEXT("the color needs no other material"), FSurfaceKey::Of(Wall) == FSurfaceKey::Of(Other));

	TSet<FSurfaceKey> Keys = {FSurfaceKey::Of(Wall)};
	const auto Add = [&](auto Change) { Box Changed; Change(Changed); Keys.Add(FSurfaceKey::Of(Changed)); };
	Add([](Box& B) { B.tiled = true; });
	Add([](Box& B) { B.panels = true; });
	Add([](Box& B) { B.glass = true; });
	Add([](Box& B) { B.surface.relief = Relief::Wood; });
	Add([](Box& B) { B.surface.glow = Glow::Lamp; });
	Add([](Box& B) { B.surface.poster = Poster::Alps; });
	TestEqual(TEXT("everything else does"), Keys.Num(), 7);

	Box Lamp, Screen;
	Lamp.surface.glow = Glow::Lamp;
	Screen.surface.glow = Glow::Code;
	TestTrue(TEXT("a screen has a picture, a lamp has none"), FSurfaceKey::Of(Screen).HasPicture() && !FSurfaceKey::Of(Lamp).HasPicture());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockMeshTest, "Meylan.Geometry.BlockMesh", Flags)
bool FBlockMeshTest::RunTest(const FString&)
{
	USurfaceLibrary* Surfaces = NewObject<USurfaceLibrary>();
	UProceduralMeshComponent* Component = NewObject<UProceduralMeshComponent>();

	// A screen, one metre wide to the east and 5 cm thick, and a wall.
	Box Screen = Block({0, 1, 0}, {1, 1.6f, 0.05f});
	Screen.surface.glow = Glow::Code;
	FBlockMesh Mesh;
	Mesh.Add(Block({-1, 0, -2}, {1, 3, 2}));
	Mesh.Add(Screen);
	Mesh.Show(*Component, *Surfaces);
	TestEqual(TEXT("one section for each material"), Component->GetNumSections(), 2);

	const FProcMeshSection& Wall = *Component->GetProcMeshSection(0);
	TestEqual(TEXT("the wall starts in its place"), Wall.SectionLocalBox.Min, FVector(-200, -100, 0), 0.01f);
	TestEqual(TEXT("and ends in its place"), Wall.SectionLocalBox.Max, FVector(200, 100, 300), 0.01f);
	int32 Inside = 0;
	for (int32 I = 0; I + 2 < Wall.ProcIndexBuffer.Num(); I += 3)
	{
		const auto At = [&](int32 K) -> const FProcMeshVertex& { return Wall.ProcVertexBuffer[Wall.ProcIndexBuffer[I + K]]; };
		// Unreal shows the side a triangle is seen turning to the left from.
		const FVector Front = (At(2).Position - At(0).Position) ^ (At(1).Position - At(0).Position);
		Inside += (Front | At(0).Normal) <= 0;
	}
	TestEqual(TEXT("its triangles are seen from outside"), Inside, 0);

	const FProcMeshSection& Lit = *Component->GetProcMeshSection(1);
	int32 Pictured = 0, Wrong = 0;
	for (const FProcMeshVertex& Corner : Lit.ProcVertexBuffer)
	{
		if (Corner.UV0.X < -0.5) continue;
		++Pictured;
		Wrong += FMath::Abs(Corner.Normal.X) < 0.9 || !FMath::IsWithinInclusive(Corner.UV0.X, 0.0, 1.0) || !FMath::IsWithinInclusive(Corner.UV0.Y, 0.0, 1.0);
	}
	TestEqual(TEXT("the picture is on the two large sides"), Pictured, 12);
	TestEqual(TEXT("and only there, whole"), Wrong, 0);

	FBlockMesh().Show(*Component, *Surfaces);
	TestEqual(TEXT("showing nothing removes it"), Component->GetNumSections(), 0);

	TestEqual(TEXT("the grain follows the longest side"), FBlockMesh::Grain(Block({0, 0, 0}, {1, 3, 2})), 1);
	TestEqual(TEXT("whichever it is"), FBlockMesh::Grain(Block({0, 0, 0}, {1, 1, 2})), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWrapTest, "Meylan.Geometry.Wrap", Flags)
bool FWrapTest::RunTest(const FString&)
{
	const TArray<FString> Lines = AMissionHud::Wrap(TEXT("LOLO: Bam! Access denied!"), 12);
	TestEqual(TEXT("cut between the words"), FString::Join(Lines, TEXT("|")), FString(TEXT("LOLO: Bam!|Access|denied!")));
	TestEqual(TEXT("a word that is too long stays whole"), AMissionHud::Wrap(TEXT("authentication"), 5).Num(), 1);
	TestTrue(TEXT("nothing to say"), AMissionHud::Wrap(FString(), 12).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWoundTest, "Meylan.Geometry.Wound", Flags)
bool FWoundTest::RunTest(const FString&)
{
	const Camera North{{1, 2, 3}, 0, 0}, East{{1, 2, 3}, UE_HALF_PI, 0};
	TestEqual(TEXT("shot from ahead"), AMissionHud::WoundAngle(North, {1, 2, -9}), 0.0, 1e-4);
	TestEqual(TEXT("from the right"), AMissionHud::WoundAngle(North, {9, 2, 3}), UE_DOUBLE_HALF_PI, 1e-4);
	TestEqual(TEXT("from the left, once turned to the right"), AMissionHud::WoundAngle(East, {1, 2, -9}), -UE_DOUBLE_HALF_PI, 1e-4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarkerTest, "Meylan.Geometry.Marker", Flags)
bool FMarkerTest::RunTest(const FString&)
{
	constexpr double Aspect = 16.0 / 9;
	const auto Place = [&](double Ahead, double Right, double Up) { return AMissionHud::MarkerPlace(FVector(Ahead, Right, Up), Aspect); };
	TestTrue(TEXT("straight ahead: in the middle"), Place(1000, 0, 0).IsNearlyZero());
	TestTrue(TEXT("to the right, upwards"), Place(1000, 200, 100).X > 0 && Place(1000, 200, 100).Y > 0);
	TestTrue(TEXT("far on the left: on the left edge"), FMath::IsNearlyEqual(Place(100, -5000, 0).X, -0.88, 1e-6));
	TestTrue(TEXT("behind, on the right: on the right edge"), FMath::IsNearlyEqual(Place(-1000, 50, 0).X, 0.88, 1e-6));
	TestTrue(TEXT("never over the messages"), Place(100, 0, 5000).Y <= 0.55);
	TestFalse(TEXT("on the eyes: still a number"), Place(0, 0, 0).ContainsNaN());
	return true;
}

#endif
