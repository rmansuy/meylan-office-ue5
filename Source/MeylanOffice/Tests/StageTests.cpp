#include <algorithm>

#include "Misc/AutomationTest.h"

#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Components/SpotLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "ProceduralMeshComponent.h"
#include "Network/NetworkNews.h"
#include "Stage/CharacterView.h"
#include "Stage/DebrisView.h"
#include "Stage/GrenadeView.h"
#include "looks/grenade_model.h"
#include "Stage/FurnitureLibrary.h"
#include "Stage/HackerGunView.h"
#include "Stage/MusicBox.h"
#include "Stage/OutdoorLibrary.h"
#include "Stage/OfficeActor.h"
#include "Stage/PartsView.h"
#include "Stage/RideView.h"
#include "Stage/RiderView.h"
#include "Stage/SkyView.h"
#include "Stage/SurfaceLibrary.h"
#include "Stage/SupervisionView.h"
#include "Stage/Units.h"
#include "Stage/WeaponView.h"
#include "Tests/TestStage.h"
#include "game/mission.h"
#include "looks/pickup_model.h"
#include "looks/weapon_model.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

template <typename T>
T* AddTo(AActor& Actor)
{
	T* Made = NewObject<T>(&Actor);
	Made->SetupAttachment(Actor.GetRootComponent());
	Made->RegisterComponent();
	return Made;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAssetsTest, "Meylan.Stage.Assets", Flags)
bool FAssetsTest::RunTest(const FString&)
{
	for (const TCHAR* Name : {TEXT("Materials/M_Surface"), TEXT("Materials/M_SurfaceInstanced"), TEXT("Materials/M_Glass"), TEXT("Materials/M_Flash"), TEXT("Materials/M_Puff"), TEXT("Materials/M_Fire"), TEXT("Materials/M_Mark"), TEXT("Materials/M_Blood"), TEXT("Materials/M_Puddle"), TEXT("Materials/M_Fall"), TEXT("Meshes/SM_Block"),
		TEXT("Maps/Meylan"), TEXT("Textures/characters/lolo"), TEXT("Textures/menu/wanted")})
		TestTrue(FString(Name) + TEXT(" exists"), FPackageName::DoesPackageExist(FString(TEXT("/Game/")) + Name));

	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(FPaths::ProjectDir() / TEXT("Import/sounds/*.wav")), true, false);
	TestTrue(TEXT("there are sounds"), !Files.IsEmpty());
	for (const FString& File : Files)
		TestTrue(File + TEXT(" is imported"), FPackageName::DoesPackageExist(TEXT("/Game/Sounds/") + FPaths::GetBaseFilename(File)));
	TestTrue(TEXT("the menu has its music"), FPackageName::DoesPackageExist(TEXT("/Game/Music/menu_1")));
	TestTrue(TEXT("there is none when it is calm"), UMusicBox::Track(MusicDirector::Mood::Calm, 1).IsEmpty());
	TestTrue(TEXT("nor the same one twice in a row"), UMusicBox::Track(MusicDirector::Mood::Fight, 1) != UMusicBox::Track(MusicDirector::Mood::Fight, 2));
	for (int32 Fights = 0; Fights < 4; ++Fights)
		for (const MusicDirector::Mood Mood : {MusicDirector::Mood::Fight, MusicDirector::Mood::Boss})
			TestTrue(TEXT("each fight has its music"), FPackageName::DoesPackageExist(TEXT("/Game/Music/") + UMusicBox::Track(Mood, Fights)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurfacesTest, "Meylan.Stage.Surfaces", Flags)
bool FSurfacesTest::RunTest(const FString&)
{
	USurfaceLibrary* Surfaces = NewObject<USurfaceLibrary>();
	FSurfaceKey Plain, Wood, Screen, Glass;
	Wood.Bumps = Relief::Wood;
	Screen.Light = Glow::Code;
	Glass.bGlass = true;
	TestTrue(TEXT("the same surface shares its material"), Surfaces->Find(Wood) == Surfaces->Find(Wood));
	TestTrue(TEXT("another one does not"), Surfaces->Find(Wood) != Surfaces->Find(Plain));
	TestTrue(TEXT("nor do the instanced cubes"), Surfaces->Find(Wood) != Surfaces->Find(Wood, true));
	TestTrue(TEXT("glass is seen through"), Surfaces->Find(Glass) && Surfaces->Find(Glass)->GetBlendMode() == BLEND_Translucent);
	float Glows = 0, Lit = 0;
	Surfaces->Find(Plain)->GetScalarParameterValue(FName(TEXT("Glow")), Glows);
	Surfaces->Find(Screen)->GetScalarParameterValue(FName(TEXT("Glow")), Lit);
	TestTrue(TEXT("a screen makes light, a wall does not"), Lit > 0 && Glows == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOfficeTest, "Meylan.Stage.Office", Flags)
bool FOfficeTest::RunTest(const FString&)
{
	const FTestStage Stage;
	const AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	const Level& Map = Office->GetLevel();
	TestTrue(TEXT("the map is read"), !Map.boxes.empty() && Map.lolo.has_value());

	TArray<UInstancedStaticMeshComponent*> Groups;
	Office->GetComponents(Groups);
	int32 Cubes = 0, Bare = 0;
	for (const UInstancedStaticMeshComponent* Group : Groups)
	{
		Cubes += Group->GetInstanceCount();
		Bare += !Group->GetStaticMesh() || !Group->GetMaterial(0) || (Group->NumCustomDataFloats > 0 && Group->CastShadow && Group->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	TestTrue(TEXT("its walls are there"), Cubes > 1000);
	TestEqual(TEXT("with a mesh, a material and, for the walls, a collision"), Bare, 0);

	TArray<UTextRenderComponent*> Labels;
	Office->GetComponents(Labels);
	TestEqual(TEXT("one text for each label"), Labels.Num(), static_cast<int32>(Map.labels.size()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFurnitureTest, "Meylan.Stage.Furniture", Flags)
bool FFurnitureTest::RunTest(const FString&)
{
	const FTestStage Stage;
	const AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	int32 Number = 0;
	for (const ModelPlace& Where : Office->GetLevel().furniture)
	{
		const FString Name = UTF8_TO_TCHAR(Where.name.c_str());
		const TArray<FFurnitureLibrary::FPiece> Pieces = FFurnitureLibrary::Pieces(Where, Number++);
		if (Pieces.IsEmpty())
		{
			TestEqual(TEXT("only the fridge keeps its simple model"), Name, FString(TEXT("kitchenFridge")));
			continue;
		}
		FBox Whole(ForceInit);
		for (const FFurnitureLibrary::FPiece& Piece : Pieces)
		{
			Whole += Piece.Mesh->GetBoundingBox().TransformBy(Piece.Place);
			TestTrue(Name + TEXT(" is a Nanite mesh with its materials"), Piece.Mesh->IsNaniteEnabled() && Piece.Mesh->GetMaterial(0));
		}
		const FVector Base = FUnits::Place(Where.base);
		TestEqual(Name + TEXT(" stands on the floor"), Whole.Min.Z, Base.Z, 0.5);
		if (Name == TEXT("pottedPlant") || Name == TEXT("extinguisher") || Name == TEXT("stationery") || Name.StartsWith(TEXT("chair"))) continue;  // they keep their proportions
		const bool bSideways = FMath::Abs(FMath::Sin(Where.yaw)) > 0.5f;
		const FVector Room = FVector(bSideways ? Where.size.x : Where.size.z, bSideways ? Where.size.z : Where.size.x, Where.size.y) * 100;
		TestEqual(Name + TEXT(" fills its room"), Whole.GetSize(), Room, 0.5f);
		TestEqual(Name + TEXT(" is in its place"), Whole.GetCenter(), Base + FVector(0, 0, Room.Z / 2), 0.5f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOutdoorTest, "Meylan.Stage.Outdoors", Flags)
bool FOutdoorTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	int32 Number = 0;
	TSet<UStaticMesh*> Kinds;
	for (const ModelPlace& Where : Office->GetLevel().outdoors)
	{
		const FString Name = UTF8_TO_TCHAR(Where.name.c_str());
		const TArray<FOutdoorLibrary::FPiece> Pieces = FOutdoorLibrary::Pieces(Where, Number++);
		if (!TestFalse(Name + TEXT(" has a mesh"), Pieces.IsEmpty())) continue;
		FBox Whole(ForceInit);
		for (const FOutdoorLibrary::FPiece& Piece : Pieces) Whole += Piece.Mesh->GetBoundingBox().TransformBy(Piece.Place);
		const FVector Base = FUnits::Place(Where.base);
		TestTrue(Name + TEXT(" stands on the ground"), FMath::Abs(Whole.Min.Z - Base.Z) < 30);  // some branches go into the grass
		if (Name != TEXT("car")) continue;
		TestTrue(TEXT("the car is between its lines"), FMath::Abs(Whole.GetCenter().X - Base.X) < 15 && FMath::Abs(Whole.GetCenter().Y - Base.Y) < 15 && Whole.GetSize().Y < 220);
		Kinds.Add(Pieces[0].Mesh);
		int32 Painted = 0;
		for (int32 Slot = 0; Slot < Pieces[0].Mesh->GetStaticMaterials().Num(); ++Slot) Painted += FOutdoorLibrary::Paint(*Pieces[0].Mesh, Slot, FLinearColor::Red, Office) != nullptr;
		TestTrue(TEXT("and painted"), Painted == 1 && Pieces[0].Paint.IsSet());
	}
	TestTrue(TEXT("the cars are of many kinds"), Kinds.Num() == 11);

	const auto Lit = [Office] {
		TInlineComponentArray<USpotLightComponent*> Lamps(Office);
		int32 Count = 0;
		for (const USpotLightComponent* Lamp : Lamps) Count += Lamp->IsVisible();
		return Count;
	};
	TestEqual(TEXT("no street lamp by day"), Lit(), 0);
	Office->ShowNight(0.8f);
	TestEqual(TEXT("all of them at night"), Lit(), static_cast<int32>(Office->GetLevel().street_lamps.size()));
	Office->ShowNight(0);
	TestEqual(TEXT("none in the next game"), Lit(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPartsTest, "Meylan.Stage.Parts", Flags)
bool FPartsTest::RunTest(const FString&)
{
	struct FPart
	{
		Mat4 placement;
		std::vector<Box> boxes;
	};
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	UPartsView* View = AddTo<UPartsView>(*Office);
	const auto Meshes = [&] {
		TArray<USceneComponent*> Children;
		View->GetChildrenComponents(false, Children);
		return Children;
	};
	Box Block;
	Block.max = {1, 1, 1};
	View->Show(std::vector<FPart>{{translation({0, 0, 0}), {Block}}, {translation({0, 2, 0}), {Block}}}, Office->GetSurfaces());
	TestEqual(TEXT("one mesh for each part"), Meshes().Num(), 2);
	TestEqual(TEXT("in its place"), Meshes()[1]->GetRelativeLocation(), FVector(0, 0, 200));
	View->Show(std::vector<FPart>{{translation({3, 0, 0}), {Block}}}, Office->GetSurfaces());
	TestEqual(TEXT("a part moves"), Meshes()[0]->GetRelativeLocation(), FVector(0, 300, 0));
	TestTrue(TEXT("and the one that is gone is hidden"), Meshes()[0]->IsVisible() && !Meshes()[1]->IsVisible());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponTest, "Meylan.Stage.Weapon", Flags)
bool FWeaponTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	UWeaponView* View = AddTo<UWeaponView>(*Office);
	Game Rules(Office->GetLevel());
	View->Show(WeaponModel(Rules), 0);
	TArray<USceneComponent*> Children;
	View->GetChildrenComponents(true, Children);
	const auto Find = [&]<typename T>(T*) {
		for (USceneComponent* Child : Children)
			if (T* Found = Cast<T>(Child)) return Found;
		return static_cast<T*>(nullptr);
	};
	USkeletalMeshComponent* Arms = Find(static_cast<USkeletalMeshComponent*>(nullptr));
	const UPartsView* Pistol = Find(static_cast<UPartsView*>(nullptr));
	const UStaticMeshComponent* Flash = nullptr;
	for (const USceneComponent* Child : View->GetAttachChildren())
		if (const UStaticMeshComponent* Plane = Cast<UStaticMeshComponent>(Child)) Flash = Plane;
	const UPointLightComponent* Light = Find(static_cast<UPointLightComponent*>(nullptr));
	if (!TestTrue(TEXT("there are arms, a pistol and a flash"), Arms && Arms->GetSkeletalMeshAsset() && Pistol && Pistol->GetNumChildrenComponents() == 2 && Flash && Light)) return false;
	TestTrue(TEXT("the head does not hide the view"), Arms->IsBoneHiddenByName(TEXT("neck_01")));
	Arms->TickAnimation(0, false);  // nothing moves alone in this world
	Arms->RefreshBoneTransforms();
	Arms->UpdateChildTransforms();
	const FVector Muzzle = View->GetMuzzle();
	AddInfo(TEXT("The muzzle is at ") + Muzzle.ToString());
	TestTrue(TEXT("the pistol is on the right, below the eyes, and looks ahead"), Muzzle.X > 50 && Muzzle.X < 90 && FMath::Abs(Muzzle.Y - 12.5) < 5 && Muzzle.Z < 0 && Muzzle.Z > -20);
	TestTrue(TEXT("no flash before the shot"), !Flash->IsVisible() && Light->Intensity == 0);
	const auto Slide = [&] { return Pistol->GetChildComponent(1)->GetRelativeLocation().X; };
	const double Closed = Slide();

	Controls Shoot;
	Shoot.shoot = true;
	Rules.update(Shoot, 1.0f / 60);
	View->Show(WeaponModel(Rules), Rules.shots());
	TestTrue(TEXT("a flash with the shot"), Flash->IsVisible() && Light->Intensity > 0);
	TestTrue(TEXT("the slide goes back"), Slide() < Closed - 2);

	TArray<const UPartsView*> Long;  // the pistol, the shotgun, the machine gun, then the axe
	TInlineComponentArray<UPartsView*> All(Office);
	for (const UPartsView* One : All)
		if (One->GetAttachParent() && One->GetAttachParent()->GetAttachParent() == View) Long.Add(One);
	if (!TestEqual(TEXT("there are a pistol, a shotgun, a machine gun and an axe"), Long.Num(), 4)) return false;
	USkeletalMeshComponent* Short = Arms;
	for (const WeaponKind Kind : {WeaponKind::Shotgun, WeaponKind::MachineGun})
	{
		Controls Change;
		Change.take = Kind;
		for (int32 I = 0; I < 60; ++I) Rules.update(Change, 1.0f / 60);
		View->Show(WeaponModel(Rules), Rules.shots());
		Arms = Cast<USkeletalMeshComponent>(Long[Kind == WeaponKind::Shotgun ? 1 : 2]->GetAttachParent());
		if (!TestTrue(TEXT("the long weapons have arms of their own"), Arms && Arms != Short && Arms->IsVisible() && !Short->IsVisible())) return false;
		Arms->TickAnimation(0, false);
		Arms->RefreshBoneTransforms();
		Arms->UpdateChildTransforms();
		TestTrue(TEXT("only the weapon in the hands is shown"), !Pistol->IsVisible() && Long[1]->IsVisible() == (Kind == WeaponKind::Shotgun) && Long[2]->IsVisible() == (Kind == WeaponKind::MachineGun));
		const FVector End = View->GetMuzzle();
		AddInfo(TEXT("The muzzle is at ") + End.ToString());
		TestTrue(TEXT("a long weapon looks ahead"), End.X > 50 && End.X < 145 && FMath::Abs(End.Y) < 20 && End.Z < 2 && End.Z > -35);
		TestEqual(TEXT("the right hand is only seen on the shotgun"), Arms->IsBoneHiddenByName(TEXT("upperarm_r")), Kind == WeaponKind::MachineGun);
		if (Kind == WeaponKind::MachineGun)
		{
			const double Far = FVector::Dist(Arms->GetBoneLocation(TEXT("middle_01_l")), Long[2]->GetComponentTransform().TransformPosition(FVector(38.7, -2, -2.3)));
			AddInfo(FString::Printf(TEXT("The knuckles are %.1f cm from the front handle"), Far));
			TestTrue(TEXT("the left hand is on its front handle"), Far < 3);
			const FVector Wrist = Arms->GetBoneLocation(TEXT("hand_l"));
			const FVector Forearm = (Wrist - Arms->GetBoneLocation(TEXT("lowerarm_l"))).GetSafeNormal(), Hand = (Arms->GetBoneLocation(TEXT("middle_01_l")) - Wrist).GetSafeNormal();
			const double Bent = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Forearm, Hand)));
			AddInfo(FString::Printf(TEXT("The wrist is bent by %.0f degrees"), Bent));
			TestTrue(TEXT("the wrist is not broken"), Bent < 35);
		}
	}
	Controls Back;
	Back.take = WeaponKind::Pistol;
	const USkeletalMeshComponent* LongArms = Arms;
	Arms = Short;
	for (int32 I = 0; I < 60; ++I) Rules.update(Back, 1.0f / 60);
	View->Show(WeaponModel(Rules), Rules.shots());
	Arms->TickAnimation(0, false);
	Arms->RefreshBoneTransforms();
	Arms->UpdateChildTransforms();
	TestTrue(TEXT("the pistol comes back in two hands"), Arms->IsVisible() && !LongArms->IsVisible() && Pistol->IsVisible() && !Arms->IsBoneHiddenByName(TEXT("upperarm_r")) && FVector::Dist(View->GetMuzzle(), Muzzle) < 2);
	TestTrue(TEXT("these arms never followed others: a piece of the skin would stay there"), !Arms->LeaderPoseComponent.IsValid() && LongArms->LeaderPoseComponent.IsValid());
	View->Hide();
	TestTrue(TEXT("everything is hidden"), !LongArms->IsVisible() && !Arms->IsVisible() && !Pistol->IsVisible() && !Flash->IsVisible() && Light->Intensity == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDebrisTest, "Meylan.Stage.Debris", Flags)
bool FDebrisTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	Level Room;
	Room.boxes = {{{-9, -1, -9}, {9, 0, 9}, {}}, {{-9, 0, -4}, {9, 3, -3}, {}}};
	Game Rules(Room);
	Debris Flying;
	const auto Step = [&](const Controls& Asked) {
		Rules.update(Asked, 1.0f / 60);
		Flying.follow(Rules, 1.0f / 60);
	};
	Controls Shoot;
	Shoot.shoot = true;
	Step(Shoot);
	UDebrisView* View = AddTo<UDebrisView>(*Office);
	const auto Show = [&] { View->Show(Flying, Rules.impacts(), Rules.camera().position, Office->GetSurfaces()); };
	Show();
	int32 Shown = 0;
	for (int32 I = 0; I < static_cast<int32>(Debris::Look::Count); ++I) Shown += View->Count(static_cast<Debris::Look>(I));
	TestEqual(TEXT("each piece is shown"), Shown, static_cast<int32>(Flying.pieces().size()));
	TestTrue(TEXT("chips, a case and a mark"), View->Count(Debris::Look::Chip) > 3 && View->Count(Debris::Look::Case) == 1 && View->CountMarks() == 1);
	for (int32 I = 0; I < 900; ++I) Step({});
	Show();
	TestTrue(TEXT("only the mark stays"), View->Count(Debris::Look::Chip) == 0 && View->Count(Debris::Look::Case) == 0 && View->CountMarks() == 1);

	// A window of the office, broken, then whole again.
	const auto Triangles = [&] {
		int32 Count = 0;
		TArray<UProceduralMeshComponent*> Meshes;
		Office->GetComponents(Meshes);
		for (UProceduralMeshComponent* Mesh : Meshes)
			for (int32 I = 0; I < Mesh->GetNumSections(); ++I) Count += Mesh->GetProcMeshSection(I)->ProcIndexBuffer.Num() / 3;
		return Count;
	};
	const int32 Whole = Triangles();
	std::vector<Box> Broken;
	for (const Box& Block : Office->GetLevel().boxes)
		if (Block.glass && Broken.empty()) Broken.push_back(Block);
	Office->ShowWindows(Broken);
	TestTrue(TEXT("teeth of glass in place of a pane"), Triangles() > Whole + 10);
	Office->ShowWindows({});
	TestEqual(TEXT("as before in a new game"), Triangles(), Whole);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWreckageTest, "Meylan.Stage.Wreckage", Flags)
bool FWreckageTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	const Level& Map = Office->GetLevel();
	TArray<UInstancedStaticMeshComponent*> Groups;
	Office->GetComponents(Groups);
	TArray<UProceduralMeshComponent*> Meshes;
	Office->GetComponents(Meshes);
	const auto Hidden = [&] {
		int32 Count = 0;
		for (const UInstancedStaticMeshComponent* Group : Groups)
			for (int32 I = 0; I < Group->GetInstanceCount(); ++I)
			{
				FTransform Place;
				Group->GetInstanceTransform(I, Place);
				Count += Place.GetLocation().Z < -50000;
			}
		return Count;
	};
	// Changes with the triangles and with their colors: a screen that is off has as many of them.
	const auto Drawn = [&] {
		int64 Sum = 0;
		for (UProceduralMeshComponent* Mesh : Meshes)
			for (int32 I = 0; I < Mesh->GetNumSections(); ++I)
				for (const FProcMeshVertex& Corner : Mesh->GetProcMeshSection(I)->ProcVertexBuffer) Sum += 1000 + Corner.Color.R + Corner.Color.G;
		return Sum;
	};
	const int64 Whole = Drawn();
	TestEqual(TEXT("all is in its place"), Hidden(), 0);
	Wreckage Broken(Map);
	double Longest = 0;
	for (int32 Kind = 0; Kind < static_cast<int32>(Fragile::Kind::Count); ++Kind)
	{
		const auto One = std::find_if(Map.fragiles.begin(), Map.fragiles.end(), [&](const Fragile& Other) { return static_cast<int32>(Other.kind) == Kind; });
		Broken.hurt(Map, One - Map.fragiles.begin(), 1000, {0, 1, 0});
		const double Start = FPlatformTime::Seconds();
		Office->ShowWreckage(Broken);
		Longest = FMath::Max(Longest, FPlatformTime::Seconds() - Start);
		TestTrue(FString::Printf(TEXT("the thing of kind %d looks broken"), Kind), Hidden() > 0 || Drawn() != Whole);
		Broken.restart(Map);
		Office->ShowWreckage(Broken);
	}
	AddInfo(FString::Printf(TEXT("longest: %.1f ms"), Longest * 1000));
	TestTrue(TEXT("fast enough to be done during a fight"), Longest < 0.02);
	TestTrue(TEXT("as new in a new game"), Hidden() == 0 && Drawn() == Whole);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModesTest, "Meylan.Stage.Modes", Flags)
bool FModesTest::RunTest(const FString&)
{
	for (const auto& [Played, Option] : {TPair<Mode, const TCHAR*>(Mode::Mission, TEXT("")), {Mode::Deathmatch, TEXT("deathmatch")}, {Mode::Hunt, TEXT("hunt")}, {Mode::Rescue, TEXT("roro")}})
	{
		const FTestStage Stage;
		if (*Option) Stage.GetWorld().URL.AddOption(Option);
		TestEqual(FString(TEXT("the address of the level says the mode: ")) + Option, static_cast<int32>(UNetworkNews::GetMode(Stage.GetWorld())), static_cast<int32>(Played));
	}

	// A player is Lolo: the body holds the weapon of that player, and puts it away once down.
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	UCharacterView* View = AddTo<UCharacterView>(*Office);
	View->DressLolo(Office->GetSurfaces());
	Game Rules(Office->GetLevel(), 1, Mode::Hunt);
	const Player& Lolo = Rules.players()[0];
	View->Show(Lolo, 0);
	TestTrue(TEXT("the body of Lolo is where the player is"), FVector::Dist(View->GetComponentLocation(), FUnits::Place(Lolo.feet())) < 1);
	const auto ShownGuns = [&] {
		TArray<USceneComponent*> Parts;
		View->GetChildrenComponents(true, Parts);
		int32 Number = 0;
		for (const USceneComponent* Part : Parts)
			if (const UHackerGunView* Gun = Cast<UHackerGunView>(Part)) Number += !Gun->bHiddenInGame;
		return Number;
	};
	TestEqual(TEXT("with a weapon"), ShownGuns(), 1);
	View->HideGun(true);
	TestEqual(TEXT("put away once down"), ShownGuns(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSupervisionTest, "Meylan.Stage.Supervision", Flags)
bool FSupervisionTest::RunTest(const FString&)
{
	const FTestStage Stage;
	TestFalse(TEXT("the host plays"), UNetworkNews::OnlyWatches(Stage.GetWorld()));
	Stage.GetWorld().URL.AddOption(TEXT("hunt"));
	Stage.GetWorld().URL.AddOption(TEXT("watch"));
	TestTrue(TEXT("or only watches"), UNetworkNews::OnlyWatches(Stage.GetWorld()));
	TestTrue(TEXT("in every mode"), UNetworkNews::GetMode(Stage.GetWorld()) == Mode::Hunt);

	const AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	for (const Mode Played : {Mode::Mission, Mode::Deathmatch, Mode::Hunt, Mode::Rescue})
	{
		Game Rules(Office->GetLevel(), 1, Played);
		Rules.only_watch();
		TestEqual(TEXT("it waits for the players"), FSupervisionView::GetNews(Rules), FString(TEXT("WAITING FOR THE PLAYERS")));
		Rules.join();
		Rules.join();
		Rules.update({}, 1.0f / 60);
		const TCHAR* Starts = Played == Mode::Mission ? TEXT("WAVE ") : Played == Mode::Hunt || Played == Mode::Rescue ? TEXT("8:00") : TEXT("DEATHMATCH");
		TestTrue(TEXT("then it tells how the game goes: ") + FSupervisionView::GetNews(Rules), FSupervisionView::GetNews(Rules).StartsWith(Starts));
		TestEqual(TEXT("and who is who"), FSupervisionView::GetState(Rules, 1), FString(Played == Mode::Hunt || Played == Mode::Rescue ? TEXT("LOLO") : TEXT("")));
		if (Played != Mode::Rescue) continue;
		TestTrue(TEXT("Roro too: ") + FSupervisionView::GetState(Rules, 2), FSupervisionView::GetState(Rules, 2).StartsWith(TEXT("RORO, JUMPS IN ")));
		TestEqual(TEXT("in the helicopter"), FString(UTF8_TO_TCHAR(Spectator::place(Rules, Rules.players()[2]).c_str())), FString(TEXT("IN THE HELICOPTER")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGrenadeTest, "Meylan.Stage.Grenades", Flags)
bool FGrenadeTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	UGrenadeView* View = AddTo<UGrenadeView>(*Office);
	const std::vector<Box> Floor{{{-9, -1, -9}, {9, 0, 9}, {}}};
	Grenades Thrown;
	Thrown.toss({0, 1.6f, 0}, {0, 0, -1}, {});
	const auto Shown = [&] {
		View->Show(GrenadeModel(Thrown).parts(), Thrown.blasts(), 1.0f / 60);
		TArray<USceneComponent*> Parts;
		View->GetChildrenComponents(true, Parts);
		int32 Count = 0;
		for (USceneComponent* Part : Parts) Count += Part->IsA<UStaticMeshComponent>() && Part->IsVisible();
		return Count;
	};
	TestEqual(TEXT("one in the air"), Shown(), 1);
	TestEqual(TEXT("no light yet"), View->GetLight(), 0.0f);
	while (Thrown.blasts().empty()) Thrown.update(Floor, 1.0f / 60);
	TestEqual(TEXT("none any more"), Shown(), 0);
	TestEqual(TEXT("the light of the blast"), View->GetLight(), 1.0f);
	Thrown.update(Floor, 1.0f / 60);
	for (int32 I = 0; I < 30; ++I) Shown();
	TestEqual(TEXT("that goes away"), View->GetLight(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPickupsTest, "Meylan.Stage.Pickups", Flags)
bool FPickupsTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	UPartsView* View = AddTo<UPartsView>(*Office);
	Pickups Items({{PickupKind::FirstAid, {}}, {PickupKind::Ammo, {1, 0, 0}}, {PickupKind::Vest, {2, 0, 0}}, {PickupKind::Grenades, {3, 0, 0}}});
	View->Show(PickupModel(Items).parts());
	TArray<USceneComponent*> Shown;
	View->GetChildrenComponents(false, Shown);
	TestEqual(TEXT("a kit, a box, a vest and two grenades"), Shown.Num(), 5);
	for (const USceneComponent* One : Shown)
	{
		const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(One);
		TestTrue(TEXT("there is a model for it"), Mesh && Mesh->GetStaticMesh());
		if (Mesh) TestTrue(TEXT("it stands on the ground"), FMath::Abs(Mesh->Bounds.GetBox().Min.Z) < 2);
	}
	Items.take(0);
	View->Show(PickupModel(Items).parts());
	int32 Left = 0;
	for (const USceneComponent* One : Shown) Left += One->IsVisible();
	TestEqual(TEXT("what is taken is gone"), Left, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRideTest, "Meylan.Stage.Ride", Flags)
bool FRideTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	URideView* View = AddTo<URideView>(*Office);
	Ride Now(Office->GetLevel());
	View->Show(Now, Office->GetSurfaces());
	TestEqual(TEXT("nothing before the victory"), View->GetNumChildrenComponents(), 0);
	Now.update(Ride::kMessage + 1);
	View->Show(Now, Office->GetSurfaces());

	const FTransform Motorbike = FUnits::Transform(MotorbikeModel::place(Now));
	TArray<USceneComponent*> Parts;
	View->GetChildrenComponents(true, Parts);
	int32 Riders = 0;
	for (USceneComponent* Part : Parts)
	{
		URiderView* Rider = Cast<URiderView>(Part);
		if (!Rider) continue;
		const bool bLolo = Rider->GetBoneIndex(TEXT("Bip01-Head")) != INDEX_NONE;
		const MotorbikeModel::Seat& Seat = bLolo ? MotorbikeModel::back() : MotorbikeModel::front();
		const auto Away = [&](const TCHAR* Bone, Vec3 From) { return FVector::Dist(Rider->GetBoneLocationByName(Bone, EBoneSpaces::WorldSpace), Motorbike.TransformPosition(FUnits::Place(From))); };
		const FString Who = bLolo ? TEXT("Lolo: ") : TEXT("the player: ");
		TestTrue(Who + TEXT("sits"), Away(bLolo ? TEXT("Bip01-Pelvis") : TEXT("pelvis"), Seat.hips) < 1);
		TestTrue(Who + TEXT("the right hand"), Away(bLolo ? TEXT("Bip01-R-Hand") : TEXT("hand_r"), Seat.hand) < 8);
		TestTrue(Who + TEXT("the left hand"), Away(bLolo ? TEXT("Bip01-L-Hand") : TEXT("hand_l"), {-Seat.hand.x, Seat.hand.y, Seat.hand.z}) < 8);
		TestTrue(Who + TEXT("the right foot"), Away(bLolo ? TEXT("Bip01-R-Foot") : TEXT("foot_r"), Seat.foot) < 16);
		Rider->RefreshBoneTransforms();
		TArray<USceneComponent*> Worn;
		Rider->GetChildrenComponents(true, Worn);
		for (USceneComponent* One : Worn)
			if (One->IsA<UProceduralMeshComponent>() && One->GetAttachSocketName() == (bLolo ? TEXT("Bip01-Head") : TEXT("head")))
			{
				One->UpdateComponentToWorld();
				const FVector Head = Rider->GetBoneLocationByName(bLolo ? TEXT("Bip01-Head") : TEXT("head"), EBoneSpaces::WorldSpace);
				TestTrue(Who + TEXT("something on the head"), FVector::Dist(One->Bounds.Origin, Head) < 25 && One->Bounds.SphereRadius > 15);
			}
		++Riders;
	}
	TestEqual(TEXT("two on the motorbike"), Riders, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkyTest, "Meylan.Stage.Night", Flags)
bool FSkyTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	ADirectionalLight* Sun = Stage.GetWorld().SpawnActor<ADirectionalLight>();
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	USkyView* View = AddTo<USkyView>(*Office);
	const auto Lights = [&] {
		TArray<USceneComponent*> Parts;
		View->GetChildrenComponents(true, Parts);
		int32 Count = 0;
		for (USceneComponent* Part : Parts) Count += Part->IsVisible();
		return Count;
	};
	View->Show(Daylight(0));
	TestTrue(TEXT("the sun shines down"), Sun->GetActorForwardVector().Z < -0.5);
	TestEqual(TEXT("no moon and no stars by day"), Lights(), 0);
	View->Show(Daylight(Daylight::kDusk));
	TestEqual(TEXT("the moon and the stars at dusk"), Lights(), 2);
	TestFalse(TEXT("the sun makes no shadow any more"), static_cast<bool>(Sun->GetLightComponent()->CastShadows));
	View->Show(Daylight(0));
	TestTrue(TEXT("the day comes back"), Lights() == 0 && Sun->GetLightComponent()->CastShadows);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHackerFallsTest, "Meylan.Stage.HackerFalls", Flags)
bool FHackerFallsTest::RunTest(const FString&)
{
	FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	const Mission Story(Office->GetLevel());
	UCharacterView* View = AddTo<UCharacterView>(*Office);
	View->DressHacker(HackerKind::Regular, Office->GetSurfaces());

	// Where Lolo works: there is a floor there.
	Hacker Who;
	Who.body = Story.lolo().body();
	Who.health = 100;
	const FVector Feet = FUnits::Place(Who.body.feet());
	View->Show(Who, 1.0f / 60);
	Stage.Play(0.2f);
	TestEqual(TEXT("alive, the body is where the rules say"), View->GetComponentLocation(), Feet, 0.1f);
	TestFalse(TEXT("and moved by them"), View->IsSimulatingPhysics());
	const double Standing = View->GetBoneLocation(TEXT("Bip01-Pelvis")).Z - Feet.Z;
	TestTrue(TEXT("it stands"), Standing > 70);

	Who.health = 0;
	View->Show(Who, 1.0f / 60);
	TestTrue(TEXT("shot, it is moved by the physics"), View->IsSimulatingPhysics());
	for (int32 I = 0; I < 20; ++I)
	{
		View->Show(Who, 0.1f);
		Stage.Play(0.1f);
	}
	// Straight from the physics: without a screen, Unreal does not move the bones after them.
	const double Lying = View->GetBodyInstance(TEXT("Bip01-Pelvis"))->GetUnrealWorldTransform().GetLocation().Z - Feet.Z;
	TestTrue(FString::Printf(TEXT("it lies on the floor, not under it: %.0f cm"), Lying), Lying > 0 && Lying < 45);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHackerGunTest, "Meylan.Stage.HackersHoldTheirGun", Flags)
bool FHackerGunTest::RunTest(const FString&)
{
	FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	const Mission Story(Office->GetLevel());
	for (const HackerKind Kind : {HackerKind::Regular, HackerKind::Brute, HackerKind::Boss})
	{
		UCharacterView* View = AddTo<UCharacterView>(*Office);
		View->DressHacker(Kind, Office->GetSurfaces());
		Hacker Who;
		Who.kind = Kind;
		Who.armed = true;
		Who.health = 100;
		Who.aiming = 0.5f;
		Who.body = Story.lolo().body();
		View->Arm(Who.gun().weapon);
		const TArray<USceneComponent*> Held = View->GetAttachChildren().FilterByPredicate([](USceneComponent* Child) { return Child->IsA<UHackerGunView>(); });
		TestEqual(TEXT("one weapon"), Held.Num(), 1);
		if (Held.Num() != 1) return false;
		UPointLightComponent* Light = nullptr;
		for (USceneComponent* Part : Held[0]->GetAttachChildren())
			if (UPointLightComponent* Found = Cast<UPointLightComponent>(Part)) Light = Found;
		if (!TestNotNull(TEXT("a flash"), Light)) return false;

		View->Show(Who, 1.0f / 60);
		View->TickAnimation(0, false);
		View->RefreshBoneTransforms();
		const FVector Ahead = FUnits::Transform(rotation_y(Who.body.yaw())).GetRotation().GetForwardVector();
		TestTrue(TEXT("it looks where the hacker looks"), (Held[0]->GetForwardVector() | Ahead) > 0.99);
		const double High = Held[0]->GetComponentLocation().Z - View->GetComponentLocation().Z;
		TestTrue(FString::Printf(TEXT("in front of the chest: %.0f cm high"), High), High > 105 && High < 190);
		TestEqual(TEXT("no flash before the shot"), Light->Intensity, 0.0f);

		// Behind a desk: as low as the rules say.
		const auto HeadHeight = [&] {
			View->Show(Who, 1.0f / 60);
			View->TickAnimation(0, false);
			View->RefreshBoneTransforms();
			return (View->GetSocketLocation(TEXT("Bip01-Head")).Z - View->GetComponentLocation().Z) / View->GetComponentScale().Z;
		};
		const double Standing = HeadHeight();
		Who.crouch = 1;
		const double Crouched = HeadHeight();
		TestTrue(FString::Printf(TEXT("the head goes down from %.0f to %.0f cm"), Standing, Crouched), Standing > 140 && Crouched < 115 && Crouched > 60);
		Who.crouch = 0;
		TestTrue(TEXT("and up again"), FMath::IsNearlyEqual(HeadHeight(), Standing, 3.0));
		Who.flash = 1;
		View->Show(Who, 1.0f / 60);
		TestTrue(TEXT("then a flash"), Light->Intensity > 0);
		Who.health = 0;
		View->Show(Who, 1.0f / 60);
		TestEqual(TEXT("and none once down"), Light->Intensity, 0.0f);

		TArray<USceneComponent*> Parts;
		View->GetChildrenComponents(true, Parts);
		View->DestroyComponent();
		int32 Left = 0;
		for (const USceneComponent* Part : Parts) Left += Part->IsRegistered();
		TestTrue(TEXT("they wear and hold something"), Parts.Num() > 3);
		TestEqual(TEXT("nothing stays in the air when the body goes"), Left, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHackerKindsTest, "Meylan.Stage.HackerKinds", Flags)
bool FHackerKindsTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	const Mission Story(Office->GetLevel());
	for (int32 I = 0; I < static_cast<int32>(HackerKind::Count); ++I)
	{
		Hacker Who;
		Who.kind = static_cast<HackerKind>(I);
		Who.body = Story.lolo().body();
		Who.health = Who.spec().health;
		UCharacterView* View = AddTo<UCharacterView>(*Office);
		View->DressHacker(Who.kind, Office->GetSurfaces());
		View->Show(Who, 1.0f / 60);
		TArray<USceneComponent*> Worn;
		View->GetChildrenComponents(true, Worn);
		const FString Name = UTF8_TO_TCHAR(Who.spec().name);
		const int32 Expected[] = {1, 1, 0, 2};  // eyes that shine; headphones; nothing; a mask with a crown, and a chain
		TestEqual(Name + TEXT(" wears what makes them easy to know"), Worn.Num(), Expected[I]);
		const double Head = View->GetSocketLocation(TEXT("Bip01-Head")).Z, Size = Who.spec().size;
		const double Eyes = FUnits::Place(Who.body.feet()).Z + 165 * Size;
		TestTrue(Name + TEXT(" is as tall as the shots expect"), Head < Eyes && Head + 25 * Size > Eyes);
		for (const FSkeletalMaterial& Slot : View->GetSkeletalMeshAsset()->GetMaterials())
			if (Slot.MaterialSlotName.ToString().Contains(TEXT("body"))) TestNotNull(Name + TEXT(" has clothes"), Slot.MaterialInterface.Get());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWalkTest, "Meylan.Stage.PeopleWalkOnTheGround", Flags)
bool FWalkTest::RunTest(const FString&)
{
	FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	UCharacterView* View = AddTo<UCharacterView>(*Office);
	View->DressHacker(HackerKind::Regular, Office->GetSurfaces());
	UBlendSpace* Walking = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/Characters/People/Anims/BS_Idle_Walk_Run.BS_Idle_Walk_Run"));
	if (!TestNotNull(TEXT("the walk is there"), Walking)) return false;
	View->PlayAnimation(Walking, true);
	for (const float Speed : {0.0f, 230.0f, 500.0f})
	{
		View->GetSingleNodeInstance()->SetBlendSpacePosition(FVector(0, Speed, 0));
		double Lowest = 1000;
		for (int32 I = 0; I < 20; ++I)
		{
			Stage.Play(0.06f);
			for (const TCHAR* Foot : {TEXT("Bip01-L-Foot"), TEXT("Bip01-R-Foot")})
				Lowest = FMath::Min(Lowest, View->GetBoneLocation(Foot).Z - View->GetComponentLocation().Z);
		}
		TestTrue(FString::Printf(TEXT("at %.0f cm/s the ankles come down to %.0f cm"), Speed, Lowest), Lowest > 4 && Lowest < 16);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrideTest, "Meylan.Stage.PeopleDoNotSlide", Flags)
bool FStrideTest::RunTest(const FString&)
{
	FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	constexpr float Frame = 1.0f / 60;
	// Along the way of the first hackers of a game: a foot on the ground stays where it is.
	Mission Story(Office->GetLevel(), 1);
	TMap<int32, UCharacterView*> Views;
	struct FFeet { FVector Last[2]; FVector Body; };
	TMap<int32, FFeet> Before;
	TMap<int32, TArray<double>> Slides;
	for (int32 I = 0; I < 60 * 40; ++I)
	{
		Story.update(Frame);
		for (const Hacker& Who : Story.hackers())
		{
			UCharacterView*& View = Views.FindOrAdd(Who.number);
			if (!View)
			{
				View = AddTo<UCharacterView>(*Office);
				View->DressHacker(Who.kind, Office->GetSurfaces());
				if (Who.armed) View->Arm(Who.gun().weapon);
			}
			View->Show(Who, Frame);
			View->TickAnimation(Frame, false);
			View->RefreshBoneTransforms();
			const FVector Body = View->GetComponentLocation();
			FFeet Now{{View->GetBoneLocation(TEXT("Bip01-L-Foot")), View->GetBoneLocation(TEXT("Bip01-R-Foot"))}, Body};
			if (const FFeet* Last = Before.Find(Who.number))
			{
				const double Moved = FVector::Dist2D(Body, Last->Body);
				const int32 Down = Now.Last[0].Z < Now.Last[1].Z ? 0 : 1;  // the other one is in the air
				if (Moved > 0.03 && FMath::IsNearlyEqual(Body.Z, Last->Body.Z, 0.01)) Slides.FindOrAdd(Who.number).Add(FVector::Dist2D(Now.Last[Down], Last->Last[Down]) / Moved);
			}
			Before.Add(Who.number, Now);
		}
	}
	TestTrue(TEXT("several of them walk"), Slides.Num() >= 3);
	for (auto& [Number, Slide] : Slides)
	{
		Slide.Sort();
		const double Usual = Slide[Slide.Num() / 2];
		TestTrue(FString::Printf(TEXT("the feet of hacker %d slide by %.0f%% of the way"), Number, Usual * 100), Usual < 0.25);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoloTest, "Meylan.Stage.LoloCarried", Flags)
bool FLoloTest::RunTest(const FString&)
{
	const FTestStage Stage;
	AOfficeActor* Office = Stage.GetWorld().SpawnActor<AOfficeActor>();
	const Mission Story(Office->GetLevel());
	UCharacterView* View = AddTo<UCharacterView>(*Office);
	View->DressLolo(Office->GetSurfaces());
	int32 Heads = 0, Axes = 0;
	for (const USceneComponent* Worn : View->GetAttachChildren()) ++(Worn->IsA<UPartsView>() ? Axes : Heads);
	TestEqual(TEXT("Lolo wears a head"), Heads, 1);
	TestEqual(TEXT("and has one axe"), Axes, 1);

	const FVector Feet = FUnits::Place(Story.lolo().body().feet());
	View->Show(Story.lolo(), false, 0.1f);
	TestTrue(TEXT("standing on the ground"), FMath::IsNearlyEqual(View->GetComponentLocation().Z, Feet.Z, 0.1) && View->GetUpVector().Z > 0.99);
	View->Show(Story.lolo(), true, 0.1f);
	TestTrue(TEXT("lying on a shoulder"), View->GetComponentLocation().Z > Feet.Z + 100 && FMath::Abs(View->GetUpVector().Z) < 0.1);
	View->Show(Story.lolo(), false, 0.1f);
	TestTrue(TEXT("back on their feet once free"), FMath::IsNearlyEqual(View->GetComponentLocation().Z, Feet.Z, 0.1) && View->GetUpVector().Z > 0.99);
	return true;
}

#endif
