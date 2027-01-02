#include "Stage/ScreenTour.h"

#include "DynamicRHI.h"
#include "HAL/PlatformMisc.h"
#include "MeylanOffice.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
constexpr int32 Settling = 200;  // frames before measuring: the light and the exposure change slowly
constexpr int32 Measured = 100;
}

FScreenTour::FScreenTour()
{
	const TCHAR* Line = FCommandLine::Get();
	FString List;
	if (FParse::Value(Line, TEXT("MeylanTour="), List, false)) List.ParseIntoArray(Views, TEXT(";"));
	FParse::Value(Line, TEXT("MeylanAdvance="), Advance);
	FString Name;
	FParse::Value(Line, TEXT("MeylanMenu="), Name);
	if (Name == TEXT("title")) Page = Menu::Page::Title;
	if (Name == TEXT("pause")) Page = Menu::Page::Pause;
	if (Name == TEXT("multiplayer")) Page = Menu::Page::Multiplayer;
	if (Name == TEXT("options")) Page = Menu::Page::Options;
	FParse::Value(Line, TEXT("MeylanNight="), Night);
	FParse::Value(Line, TEXT("MeylanRide="), Ride);
	FParse::Value(Line, TEXT("MeylanPlayers="), Players);
	if (FParse::Param(Line, TEXT("MeylanDeathmatch"))) Played = Mode::Deathmatch;
	if (FParse::Param(Line, TEXT("MeylanHunt"))) Played = Mode::Hunt;
	if (FParse::Param(Line, TEXT("MeylanRoro"))) Played = Mode::Rescue;
	FParse::Value(Line, TEXT("MeylanMe="), Me);
	FString From;
	if (FParse::Value(Line, TEXT("MeylanWatch="), From)) Watch = From == TEXT("behind") ? Spectator::View::Behind : From == TEXT("free") ? Spectator::View::Free : Spectator::View::Eyes;
	bFrozen = FParse::Param(Line, TEXT("MeylanFreeze"));
}

Camera FScreenTour::Look(const Game& Rules) const
{
	const Mission* Story = Rules.mission();
	if (ShowsPlayer()) return Rules.camera();
	const FString& View = Current();
	TArray<FString> Parts;
	if (View.ParseIntoArrayWS(Parts) == 5)
	{
		const auto Part = [&](int32 I) { return FCString::Atof(*Parts[I]); };
		return {{Part(0), Part(1), Part(2)}, FMath::DegreesToRadians(Part(3)), FMath::DegreesToRadians(Part(4))};
	}
	if (!Story) return Rules.camera();
	Vec3 At = Story->lolo().body().feet();
	float Yaw = Story->lolo().body().yaw(), Far = 2.6f;
	if (View.StartsWith(TEXT("hacker")))  // the last one, or the one with this number: hacker0, hacker1...
		for (const Hacker& Who : Story->hackers())
			if (View.Len() == 6 || FCString::Atoi(*View.Mid(6)) == Who.number) At = Who.body.feet(), Yaw = Who.body.yaw();
	if (View == TEXT("truck")) At = Story->truck().place(), Yaw = Story->truck().yaw(), Far = 9;
	// In front, looking back, turning around until no wall is in the way.
	const Vec3 Middle = At + Vec3{0, 1.0f, 0};
	float Best = 0, BestYaw = Yaw;
	for (float Turn : {0.4f, -0.4f, 0.9f, -0.9f, 1.5f, -1.5f, 2.2f, -2.2f, 3.1f})
	{
		const Vec3 Front{FMath::Sin(Yaw + Turn), 0, -FMath::Cos(Yaw + Turn)};
		float Free = Far + 0.3f;
		for (const Box& Block : Rules.level().solids())
			if (const auto Hit = Block.hit_by_ray(Middle, Front)) Free = FMath::Min(Free, *Hit);
		if (Free > Best + 0.2f) Best = Free, BestYaw = Yaw + Turn;
	}
	const Vec3 Front{FMath::Sin(BestYaw), 0, -FMath::Cos(BestYaw)};
	return {Middle + Front * (Best - 0.3f) + Vec3{0, 0.1f * Far, 0}, BestYaw + UE_PI, -0.13f};
}

void FScreenTour::Tick(float Seconds)
{
	if (!IsOn() || Number > Views.Num()) return;
	if (Number == Views.Num())
	{
		if (++Frames > 10) FPlatformMisc::RequestExit(false), ++Number;
		return;
	}
	if (++Frames > Settling)
	{
		Times.Add(Seconds * 1000);
		GpuTimes.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
	}
	if (Frames == Settling + Measured)
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Tour/%d.png"), Number + 1), true, false);
	if (Frames < Settling + Measured + 5) return;
	Times.Sort();
	GpuTimes.Sort();
	UE_LOG(LogMeylan, Display, TEXT("Tour %d (%s): %.1f ms, 95%% under %.1f ms, graphics card %.1f ms"), Number + 1, *Current(), Times[Times.Num() / 2],
		Times[Times.Num() * 95 / 100], GpuTimes[GpuTimes.Num() / 2]);
	Times.Reset();
	GpuTimes.Reset();
	Frames = 0;
	++Number;
}
