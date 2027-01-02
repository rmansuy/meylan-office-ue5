#include "Stage/MissionHud.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Stage/HudText.h"
#include "Stage/MenuDesk.h"
#include "Stage/MenuView.h"
#include "Stage/MissionActor.h"
#include "Stage/SupervisionView.h"
#include "Stage/Units.h"

namespace
{
const FLinearColor White(1, 1, 1);
const FLinearColor Green(0.10f, 0.90f, 0.17f);
const FLinearColor Red(1.0f, 0.07f, 0.04f);
const FLinearColor Orange(1.0f, 0.38f, 0.02f);
const FLinearColor Blue(0.10f, 0.42f, 1.0f);
FString NameOf(int32 Player) { return FString::Printf(TEXT("PLAYER %d"), Player + 1); }
constexpr float Edge = 0.88f;  // the markers stay inside this part of the screen
}

void AMissionHud::DrawHUD()
{
	Super::DrawHUD();
	const Game* Now = nullptr;
	const UMenuDesk* Desk = nullptr;
	const Ride* Leaving = nullptr;
	const Spectator* Watching = nullptr;
	FString Words, News;
	for (const AMissionActor* Actor : TActorRange<AMissionActor>(GetWorld()))
	{
		Now = Actor->GetGame();
		Words = Actor->GetWords();
		News = Actor->GetNews();
		Desk = Actor->GetDesk();
		Watching = Actor->GetWatching();
		Leaving = &Actor->GetRide();
	}
	if (!Now || !Canvas) return;
	if (Desk && Desk->IsOpen())
	{
		FMenuView::Draw(*Canvas, Desk->GetMenu(), News);
		return;
	}

	if (Watching) return DrawSupervision(*Now, *Watching, News);
	if (Leaving && Leaving->on())
	{
		DrawDark(Leaving->dark());
		DrawWords(Words);
		if (!Leaving->over()) return;
		DrawLine(TEXT("LOLO IS SAFE. THE END"), 0.78f, 0.10f, White);
		DrawLine(TEXT("Press R to play again"), 0.64f, 0.045f, White);
		return;
	}

	const FVector2D Middle(Canvas->ClipX / 2, Canvas->ClipY / 2);
	const float Long = Canvas->ClipY * 0.0125f, Thin = FMath::Max(1.0f, Canvas->ClipY * 0.00125f);
	const FLinearColor Cross = Now->won() ? Green : White;
	DrawRect(Cross, Middle.X - Long, Middle.Y - Thin, Long * 2, Thin * 2);
	DrawRect(Cross, Middle.X - Thin, Middle.Y - Long, Thin * 2, Long * 2);

	DrawWords(Words);
	if (!News.IsEmpty()) DrawLine(News, 0.97f, 0.03f, Orange);
	if (const Deathmatch* Match = Now->match()) return DrawMatch(*Now, *Match);
	if (const Hunt* Chase = Now->hunt()) return DrawHunt(*Now, *Chase);
	DrawPlayers(*Now);

	const Mission* Story = Now->mission();
	if (!Story) return;
	if (Story->state() == Mission::State::Playing && !Now->health().down())
	{
		const bool bKidnapped = Story->kidnapper() != nullptr;
		DrawMarker(TEXT("LOLO"), Story->lolo().body().feet() + Vec3{0, bKidnapped ? 2.3f : 1.9f, 0}, 0.045f, Orange);
		if (bKidnapped) DrawMarker(TEXT("TRUCK"), Story->truck().place() + Vec3{0, 3, 0}, 0.035f, Red);
	}
	DrawWound(Now->health(), Now->camera());
	if (!Now->won() && !Now->lost()) DrawPlayed(*Now);
	DrawMessages(*Now, *Story);
	if (Leaving) DrawDark(Leaving->dark());
}

void AMissionHud::DrawSupervision(const Game& Now, const Spectator& Watching, const FString& News)
{
	if (Watching.sees_somebody() && !Now.ride().on())
	{
		const bool bEyes = Watching.view() == Spectator::View::Eyes;
		for (int32 I = 0; I < static_cast<int32>(Now.players().size()); ++I)
		{
			const Player& Who = Now.players()[I];
			if (Who.gone() || Who.aloft() || (bEyes && &Who == &Now.me()) || (Now.hunt() && Now.hunt()->is_lolo(I))) continue;
			DrawMarker(Now.hunt() && Now.hunt()->is_roro(I) ? FString(TEXT("RORO")) : NameOf(I), Who.feet() + Vec3{0, Who.down() ? 0.7f : 2.05f, 0}, 0.026f, Who.down() ? Red : Green);
		}
		const bool bIsLolo = bEyes && Now.hunt() && &Now.me() == &Now.players()[FMath::Max(0, Now.hunt()->lolo())];
		if (Now.mission() && !Now.over() && !bIsLolo) DrawMarker(TEXT("LOLO"), Now.mission()->lolo().body().feet() + Vec3{0, Now.lolo_carried() ? 2.5f : 2.2f, 0}, 0.035f, Orange);
		if (bEyes && !Now.me().down() && !Now.over()) DrawWeapon(Now.arsenal()), DrawGrenades(Now.grenades());
	}
	FSupervisionView::Draw(*Canvas, Now, Watching);
	if (!News.IsEmpty()) DrawLine(News, 0.76f, 0.045f, Orange);
}

void AMissionHud::DrawPlayed(const Game& Now)
{
	DrawWeapon(Now.arsenal());
	DrawGrenades(Now.grenades());
	DrawHealth(Now.health());
	DrawPickup(Now);
}

void AMissionHud::DrawMatch(const Game& Now, const Deathmatch& Match)
{
	const int32 Me = static_cast<int32>(&Now.me() - Now.players().data());
	if (Match.over())
	{
		DrawDark(0.45f);
		const int32 Best = Match.winner();
		DrawLine(Best == Me ? FString(TEXT("YOU WIN!")) : Best == Deathmatch::kNobody ? FString(TEXT("NOBODY WINS: A DRAW")) : NameOf(Best) + TEXT(" WINS"), 0.70f, 0.12f, Best == Me ? Green : Orange);
		DrawScores(Match, Me, 0.48f);
		if (Now.may_start_again()) DrawLine(TEXT("Press R to play again"), -0.70f, 0.05f, White);
		return;
	}
	DrawWound(Now.health(), Now.camera());
	const int32 Seconds = FMath::CeilToInt32(Match.left());
	DrawLine(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), 0.90f, 0.06f, Seconds <= 60 ? Red : White);
	const std::vector<int> Ranking = Match.ranking();
	const int32 Kills = Match.score(Me).kills;
	if (Match.waiting()) DrawLine(TEXT("WAITING FOR ANOTHER PLAYER"), 0.78f, 0.04f, Orange);
	else
	{
		const int32 First = Ranking[0] == Me ? Ranking[1] : Ranking[0];  // the best of the others
		DrawLine(FString::Printf(TEXT("YOU %d   -   %s %d"), Kills, *NameOf(First), Match.score(First).kills), 0.78f, 0.035f, White);
	}
	DrawKills(Match, Me);
	const APlayerController* Player = GetOwningPlayerController();
	if (Now.health().down())
	{
		DrawLine(TEXT("YOU ARE DOWN"), 0.60f, 0.09f, Red);
		DrawLine(FString::Printf(TEXT("Back in %d"), FMath::Max(1, FMath::CeilToInt32(Match.before_back(Me)))), 0.47f, 0.045f, White);
		DrawScores(Match, Me, 0.28f);
		return;
	}
	if (const auto Seen = Now.rival_in_sight()) DrawMarker(NameOf(static_cast<int32>(*Seen)), Now.players()[*Seen].feet() + Vec3{0, 2.05f, 0}, 0.028f, Red);
	DrawPlayed(Now);
	if (Match.is_protected(Me)) DrawLine(TEXT("PROTECTED"), -0.62f, 0.035f, Blue);
	if (Player && Player->IsInputKeyDown(EKeys::Tab)) DrawScores(Match, Me, 0.48f);
}

void AMissionHud::DrawHunt(const Game& Now, const Hunt& Chase)
{
	const int32 Me = static_cast<int32>(&Now.me() - Now.players().data());
	if (Chase.over()) return DrawHuntEnd(Chase, Me);
	const bool bLolo = Chase.is_lolo(Me), bCarried = Now.lolo_carried();
	const Mission& Story = *Now.mission();
	DrawWound(Now.health(), Now.camera());
	const int32 Seconds = FMath::CeilToInt32(Chase.left());
	DrawLine(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), 0.90f, 0.06f, Seconds <= 60 ? Red : White);
	const bool bBegins = Hunt::kLasts - Chase.left() < 8;
	if (bLolo)
	{
		if (Chase.lolo_down())
		{
			DrawLine(bCarried ? TEXT("THEY ARE TAKING YOU TO THEIR TRUCK!") : TEXT("YOU ARE DOWN"), 0.60f, 0.08f, Red);
			DrawLine(TEXT("CLICK AS FAST AS YOU CAN TO BREAK FREE"), 0.46f, 0.045f, White);
			DrawGauge(Chase.freed(), 0.38f, Green);
			return;
		}
		if (bBegins) DrawLine(TEXT("YOU ARE LOLO"), 0.60f, 0.09f, Orange);
		DrawLine(bBegins ? TEXT("Hold on until the end: the hackers want to take you to their truck") : Story.seen() ? TEXT("THEY KNOW WHERE YOU ARE") : TEXT("HOLD ON"), 0.78f, 0.035f, Story.seen() && !bBegins ? Orange : White);
		if (Chase.roro() != Hunt::kNobody) DrawFriend(Now, Chase);
	}
	else if (Chase.is_roro(Me))
	{
		if (!DrawRoro(Now, Chase, Me)) return;
	}
	else
	{
		for (int32 I = 0; I < static_cast<int32>(Now.players().size()); ++I)
		{
			const Player& Who = Now.players()[I];
			if (I != Me && !Who.gone() && !Who.down() && !Chase.with_lolo(I)) DrawMarker(NameOf(I), Who.feet() + Vec3{0, 2.05f, 0}, 0.028f, Green);
		}
		const bool bMine = Chase.carrier() == Me;
		if (!bMine && (Story.seen() || bCarried)) DrawMarker(TEXT("LOLO"), Story.lolo().body().feet() + Vec3{0, bCarried ? 2.3f : 1.9f, 0}, 0.045f, Orange);
		if (bCarried) DrawMarker(TEXT("TRUCK"), Story.truck().place() + Vec3{0, 3, 0}, 0.035f, Red);
		if (Now.health().down())
		{
			DrawLine(TEXT("YOU ARE DOWN"), 0.60f, 0.09f, Red);
			DrawLine(FString::Printf(TEXT("Back in %d"), FMath::Max(1, FMath::CeilToInt32(Chase.before_back(Me)))), 0.47f, 0.045f, White);
			return;
		}
		if (bBegins) DrawLine(TEXT("YOU ARE A HACKER"), 0.60f, 0.09f, Orange);
		const TCHAR* Order = bMine ? TEXT("CARRY LOLO TO THE TRUCK!") : bCarried ? TEXT("LOLO IS CAUGHT: TO THE TRUCK!") : Chase.lolo_down() ? TEXT("LOLO IS DOWN: STAY CLOSE TO LIFT THEM") : Story.seen() ? TEXT("LOLO IS SEEN") : TEXT("FIND LOLO, AND TAKE THEM TO THE TRUCK");
		DrawLine(Order, 0.78f, 0.04f, bMine || bCarried || Chase.lolo_down() ? Orange : White);
		if (bCarried || Chase.lolo_down()) DrawGauge(Chase.freed(), 0.71f, Red);
		if (Chase.is_stunned(Me)) DrawLine(TEXT("LOLO BROKE FREE!"), 0.30f, 0.06f, Red);
		if (bMine) return DrawHealth(Now.health());  // both hands are taken
	}
	DrawPlayed(Now);
	if (Chase.is_protected(Me)) DrawLine(TEXT("PROTECTED"), -0.62f, 0.035f, Blue);
}

void AMissionHud::DrawFriend(const Game& Now, const Hunt& Chase)
{
	const Player& Roro = Now.players()[Chase.roro()];
	const int32 Before = FMath::CeilToInt32(Chase.before_back(Chase.roro()));
	if (Roro.aloft() || Roro.down()) DrawLine(FString::Printf(TEXT("RORO JUMPS IN %d"), FMath::Max(1, Before)), 0.71f, 0.032f, Green);
	else if (Roro.arrival().flying()) DrawLine(TEXT("RORO IS COMING!"), 0.71f, 0.04f, Green);
	if (!Roro.aloft()) DrawMarker(TEXT("RORO"), Roro.feet() + Vec3{0, Roro.down() ? 0.7f : 2.05f, 0}, 0.032f, Roro.down() ? Red : Green);
}

bool AMissionHud::DrawRoro(const Game& Now, const Hunt& Chase, int32 Me)
{
	const Mission& Story = *Now.mission();
	const bool bCarried = Now.lolo_carried(), bDown = Chase.lolo_down();
	DrawMarker(TEXT("LOLO"), Story.lolo().body().feet() + Vec3{0, bCarried ? 2.3f : bDown ? 0.7f : 2.05f, 0}, 0.04f, Orange);
	if (bCarried) DrawMarker(TEXT("TRUCK"), Story.truck().place() + Vec3{0, 3, 0}, 0.035f, Red);
	const int32 Before = FMath::Max(1, FMath::CeilToInt32(Chase.before_back(Me)));
	if (Now.me().aloft())
	{
		DrawLine(TEXT("YOU ARE RORO"), 0.60f, 0.09f, Orange);
		DrawLine(FString::Printf(TEXT("You jump in %d"), Before), 0.47f, 0.05f, White);
		DrawLine(bCarried ? TEXT("LOLO IS BEING KIDNAPPED!") : bDown ? TEXT("LOLO IS DOWN") : TEXT("Until then, Lolo is alone"), 0.78f, 0.035f, bCarried || bDown ? Red : White);
		return false;
	}
	if (Now.me().down())
	{
		DrawLine(TEXT("YOU ARE DOWN"), 0.60f, 0.09f, Red);
		DrawLine(FString::Printf(TEXT("You jump again in %d"), Before), 0.47f, 0.045f, White);
		return false;
	}
	DrawLine(bCarried ? TEXT("STOP THEM BEFORE THE TRUCK!") : bDown ? TEXT("LOLO IS DOWN: STAY CLOSE TO HELP THEM UP") : TEXT("FIGHT WITH LOLO"), 0.78f, 0.04f, bCarried || bDown ? Orange : White);
	if (bCarried || bDown) DrawGauge(Chase.freed(), 0.71f, Green);
	const Arrival::Phase Phase = Now.arrival().phase();
	if (Phase == Arrival::Phase::Aboard) DrawLine(TEXT("Get ready to jump"), 0.60f, 0.045f, Orange);
	if (Phase == Arrival::Phase::Gliding) DrawLine(TEXT("Move to steer, Shift to go down faster"), 0.60f, 0.045f, Orange);
	return true;
}

void AMissionHud::DrawHuntEnd(const Hunt& Chase, int32 Me)
{
	DrawDark(0.45f);
	const bool bHeld = Chase.ending() == Hunt::End::Held, bWon = bHeld == Chase.with_lolo(Me);
	DrawLine(bHeld ? TEXT("LOLO HELD ON!") : TEXT("THE HACKERS TOOK LOLO AWAY"), 0.70f, 0.10f, bWon ? Green : Red);
	DrawLine(bWon ? TEXT("YOU WIN") : TEXT("YOU LOSE"), 0.55f, 0.06f, White);
	const double Half = Canvas->ClipY / 2, Middle = Canvas->ClipX / 2;
	const std::vector<int> Ranking = Chase.ranking();
	constexpr double Step = 0.095, Top = 0.36;
	DrawRect(FLinearColor(0, 0, 0, 0.6f), Middle - Half * 0.75, Half * (1 - Top - 0.07), Half * 1.5, Half * ((Ranking.size() + 1) * Step + 0.05));
	double Y = Half * (1 - Top);
	const auto Line = [&](const FString& Who, const FString& Held, FLinearColor Color) {
		DrawTextAt(Who, FVector2D(Middle - Half * 0.35, Y), 0.04f, Color);
		DrawTextAt(Held, FVector2D(Middle + Half * 0.38, Y), 0.04f, Color);
		Y += Half * Step;
	};
	Line(TEXT("PLAYER"), TEXT("HELD AS LOLO"), FLinearColor(0.35f, 0.35f, 0.35f));
	for (const int32 Number : Ranking)
	{
		const int32 Held = FMath::FloorToInt32(Chase.held(Number));
		Line(Number == Me ? TEXT("YOU") : NameOf(Number), Held < 0 ? FString(TEXT("-")) : FString::Printf(TEXT("%d:%02d"), Held / 60, Held % 60), Number == Me ? Orange : White);
	}
	if (Chase.may_start_again()) DrawLine(TEXT("Press R for the next round: somebody else is Lolo"), -0.70f, 0.045f, White);
}

void AMissionHud::DrawGauge(float Part, float Height, FLinearColor Color)
{
	const double Half = Canvas->ClipY / 2, Width = Half * 0.7, Thick = FMath::Max(4.0, Half * 0.028);
	DrawRect(FLinearColor(0, 0, 0, 0.6f), Canvas->ClipX / 2 - Width / 2, Half * (1 - Height), Width, Thick);
	DrawRect(Color, Canvas->ClipX / 2 - Width / 2, Half * (1 - Height), Width * Part, Thick);
}

void AMissionHud::DrawKills(const Deathmatch& Match, int32 Me)
{
	const double Half = Canvas->ClipY / 2;
	double Y = Half * 0.10;
	for (const Deathmatch::Kill& Kill : Match.news())
	{
		const FString How = Kill.weapon == WeaponKind::Count ? FString(TEXT("GRENADE")) : UTF8_TO_TCHAR(Arsenal::spec(Kill.weapon).name);
		const FString Victim = Kill.victim == Me ? FString(TEXT("YOU")) : NameOf(Kill.victim);
		const FString Killer = Kill.killer == Me ? FString(TEXT("YOU")) : NameOf(Kill.killer);
		DrawTextAt(Kill.killer == Deathmatch::kNobody ? Victim + TEXT("  -  OWN GRENADE") : Killer + TEXT("  >  ") + Victim + TEXT("  -  ") + How, FVector2D(Canvas->ClipX - Half * 0.62, Y), 0.028f,
			Kill.killer == Me ? Green : Kill.victim == Me ? Red : White);
		Y += Half * 0.07;
		if (Kill.killer == Me && Kill.age < 2) DrawLine(TEXT("YOU GOT ") + Victim, -0.30f, 0.05f, Green);
	}
}

void AMissionHud::DrawScores(const Deathmatch& Match, int32 Me, float Top)
{
	const double Half = Canvas->ClipY / 2, Middle = Canvas->ClipX / 2;
	const std::vector<int> Ranking = Match.ranking();
	constexpr double Step = 0.095;
	DrawRect(FLinearColor(0, 0, 0, 0.6f), Middle - Half * 0.75, Half * (1 - Top - 0.07), Half * 1.5, Half * ((Ranking.size() + 1) * Step + 0.05));
	double Y = Half * (1 - Top);
	const auto Line = [&](const FString& Who, const FString& Kills, const FString& Falls, FLinearColor Color) {
		DrawTextAt(Who, FVector2D(Middle - Half * 0.38, Y), 0.04f, Color);
		DrawTextAt(Kills, FVector2D(Middle + Half * 0.22, Y), 0.04f, Color);
		DrawTextAt(Falls, FVector2D(Middle + Half * 0.55, Y), 0.04f, Color);
		Y += Half * Step;
	};
	Line(TEXT("PLAYER"), TEXT("KILLS"), TEXT("FALLS"), FLinearColor(0.35f, 0.35f, 0.35f));
	for (const int32 Number : Ranking)
	{
		const Deathmatch::Score Now = Match.score(Number);
		Line(Number == Me ? TEXT("YOU") : NameOf(Number), FString::FromInt(Now.kills), FString::FromInt(Now.falls), Number == Me ? Orange : White);
	}
}

void AMissionHud::DrawPlayers(const Game& Now)
{
	for (int32 I = 0; I < static_cast<int32>(Now.players().size()); ++I)
	{
		const Player& Who = Now.players()[I];
		if (&Who == &Now.me() || Who.gone()) continue;
		DrawMarker(FString::Printf(TEXT("PLAYER %d%s"), I + 1, Who.down() ? TEXT("  DOWN") : TEXT("")), Who.feet() + Vec3{0, Who.down() ? 0.7f : 2.05f, 0}, 0.028f, Who.down() ? Red : Green);
	}
}

void AMissionHud::DrawDark(float Dark)
{
	if (Dark > 0) DrawRect(FLinearColor(0, 0, 0, Dark), 0, 0, Canvas->ClipX, Canvas->ClipY);
}

void AMissionHud::DrawBoss(const Hacker& Boss)
{
	const double Half = Canvas->ClipY / 2, Width = Half * 0.9, Height = FMath::Max(4.0, Half * 0.022), Y = Half * 0.165, X = Canvas->ClipX / 2 - Width * 0.36;
	DrawTextAt(UTF8_TO_TCHAR(Boss.spec().name), FVector2D(X - Half * 0.16, Y + Height / 2), 0.034f, Red);
	DrawRect(FLinearColor(0, 0, 0, 0.6f), X, Y, Width, Height);
	DrawRect(Red, X, Y, Width * Boss.health / Boss.spec().health, Height);
}

void AMissionHud::DrawHealth(const Health& Now)
{
	const double Half = Canvas->ClipY / 2, Width = Half * 0.5, Height = FMath::Max(5.0, Half * 0.03), X = Half * 0.1, Y = Half * 1.80;
	const float Part = Now.left() / Health::kFull;
	const FLinearColor Color = Part > 0.6f ? Green : Part > 0.3f ? Orange : Red;
	DrawTextAt(TEXT("HEALTH"), FVector2D(X + Half * 0.085, Y - Half * 0.06), 0.035f, White);
	DrawRect(FLinearColor(0, 0, 0, 0.6f), X, Y, Width, Height);
	DrawRect(Color, X, Y, Width * Part, Height);
	if (Now.vest() <= 0) return;
	DrawRect(FLinearColor(0, 0, 0, 0.6f), X, Y + Height * 1.6, Width, Height * 0.6);
	DrawRect(Blue, X, Y + Height * 1.6, Width * Now.vest() / Health::kVest, Height * 0.6);
	DrawTextAt(TEXT("VEST"), FVector2D(X + Width + Half * 0.06, Y + Height * 1.9), 0.026f, Blue);
}

void AMissionHud::DrawPickup(const Game& Now)
{
	static const TCHAR* const Names[] = {TEXT("FIRST AID KIT"), TEXT("AMMUNITION"), TEXT("BULLETPROOF VEST"), TEXT("GRENADES"), TEXT("SHOTGUN"), TEXT("MACHINE GUN"), TEXT("AXE")};
	static const TCHAR* const Given[] = {TEXT("HEALTH RESTORED"), TEXT("AMMUNITION FOUND"), TEXT("VEST ON"), TEXT("2 MORE GRENADES"), TEXT("SHOTGUN"), TEXT("MACHINE GUN"), TEXT("AXE")};
	if (const auto News = Now.just_taken()) DrawLine(Given[static_cast<int32>(*News)], -0.45f, 0.045f, Green);
	if (const auto Seen = Now.pickup_in_sight())
	{
		const PickupPlace& Item = Now.pickups().places()[*Seen];
		DrawMarker(Names[static_cast<int32>(Item.kind)], Item.base + Vec3{0, 0.5f, 0}, 0.03f, White);
	}
}

void AMissionHud::DrawWound(const Health& Now, const Camera& Eyes)
{
	const float Weak = FMath::Clamp(1 - Now.left() / 40, 0.0f, 1.0f), Strength = FMath::Max(Now.pain(), Weak * 0.6f);
	if (Strength <= 0) return;
	// Strips over each other: darker near the edges of the screen.
	constexpr int32 Strips = 32;
	const FLinearColor Color(0.5f, 0, 0, 0.014f * Strength);
	for (int32 I = 1; I <= Strips; ++I)
	{
		const float Wide = Canvas->ClipY * 0.22f * I / Strips;
		DrawRect(Color, 0, 0, Canvas->ClipX, Wide);
		DrawRect(Color, 0, Canvas->ClipY - Wide, Canvas->ClipX, Wide);
		DrawRect(Color, 0, Wide, Wide, Canvas->ClipY - 2 * Wide);
		DrawRect(Color, Canvas->ClipX - Wide, Wide, Wide, Canvas->ClipY - 2 * Wide);
	}
	if (Now.pain() <= 0) return;
	const double Middle = WoundAngle(Eyes, Now.from()), Far = Canvas->ClipY * 0.16;
	const auto At = [&](double Angle) { return FVector2D(Canvas->ClipX / 2 + FMath::Sin(Angle) * Far, Canvas->ClipY / 2 - FMath::Cos(Angle) * Far); };
	for (int32 I = -4; I < 4; ++I)
	{
		FCanvasLineItem Line(At(Middle + I * 0.08), At(Middle + (I + 1) * 0.08));
		Line.LineThickness = Canvas->ClipY * 0.009f;
		Line.SetColor(FLinearColor(1, 0.05f, 0.03f, Now.pain()));
		Line.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Line);
	}
}

double AMissionHud::WoundAngle(const Camera& Eyes, Vec3 From)
{
	const Vec3 Way = From - Eyes.position;
	return FMath::UnwindRadians(FMath::Atan2(Way.x, -Way.z) - Eyes.yaw);
}

void AMissionHud::DrawWeapon(const Arsenal& Weapons)
{
	const WeaponSpec& Spec = Weapons.spec();
	const double Half = Canvas->ClipY / 2, X = Canvas->ClipX - Half * 0.32;
	const bool bBlade = Spec.reach > 0;
	const bool bEmpty = Weapons.rounds() == 0, bFew = Weapons.rounds() * 5 <= Spec.magazine;
	const FString Spare = Weapons.spare() < 0 ? FString(TEXT("\u221E")) : FString::FromInt(Weapons.spare());
	if (!bBlade) DrawTextAt(FString::Printf(TEXT("%d / %s"), Weapons.rounds(), *Spare), FVector2D(X, Half * 1.80), 0.075f, bEmpty ? Red : bFew && Spec.magazine > 1 ? Orange : White);
	DrawTextAt(UTF8_TO_TCHAR(Spec.name), FVector2D(X, Half * (bBlade ? 1.80 : 1.68)), bBlade ? 0.075f : 0.035f, White);
	for (int32 I = 0; I < static_cast<int32>(WeaponKind::Count); ++I)
		if (Weapons.has(static_cast<WeaponKind>(I))) DrawTextAt(FString::FromInt(I + 1), FVector2D(X + (I - 1) * Half * 0.09, Half * 1.92), 0.032f, I == static_cast<int32>(Weapons.kind()) ? Orange : FLinearColor(0.35f, 0.35f, 0.35f));
	if (Weapons.reloading() && !Spec.pump)
	{
		const float Width = Half * 0.36f, Height = FMath::Max(3.0f, Half * 0.014f);
		DrawRect(FLinearColor(0, 0, 0, 0.6f), Canvas->ClipX / 2 - Width / 2, Half * 1.14, Width, Height);
		DrawRect(White, Canvas->ClipX / 2 - Width / 2, Half * 1.14, Width * Weapons.reloaded(), Height);
		DrawLine(TEXT("RELOADING"), -0.21f, 0.032f, White);
	}
	else if (Weapons.out_of_ammo()) DrawLine(TEXT("NO AMMUNITION LEFT   -   1 FOR THE PISTOL"), -0.18f, 0.042f, Red);
	else if (bEmpty && !Spec.pump) DrawLine(TEXT("PRESS R TO RELOAD"), -0.18f, 0.042f, Red);
}

void AMissionHud::DrawGrenades(const Grenades& Now)
{
	const double Half = Canvas->ClipY / 2, X = Canvas->ClipX - Half * 0.32;
	const int32 Left = Now.left();
	DrawTextAt(FString::Printf(TEXT("G   GRENADES  %d"), Left), FVector2D(X, Half * 1.56), 0.035f, Left == 0 ? FLinearColor(0.35f, 0.35f, 0.35f) : Left == 1 ? Orange : White);
}

void AMissionHud::DrawWords(const FString& Words)
{
	if (Words.IsEmpty()) return;
	constexpr float Size = 0.042f, Step = 0.105f, Bottom = -0.86f;
	const TArray<FString> Lines = Wrap(Words, 46);
	int32 Longest = 0;
	for (const FString& Line : Lines) Longest = FMath::Max(Longest, Line.Len());
	const float Half = Canvas->ClipY / 2;
	const float Width = (Longest + 3) * Size * 0.85f * Half, Height = (Lines.Num() * Step + 0.02f) * Half;
	DrawRect(FLinearColor(0, 0, 0, 0.6f), Canvas->ClipX / 2 - Width / 2, Half * (1 - Bottom + Step / 2 + 0.01f) - Height, Width, Height);
	for (int32 I = 0; I < Lines.Num(); ++I) DrawLine(Lines[I], Bottom + (Lines.Num() - 1 - I) * Step, Size, White);
}

TArray<FString> AMissionHud::Wrap(const FString& Text, int32 Longest)
{
	TArray<FString> Words, Lines;
	Text.ParseIntoArrayWS(Words);
	for (const FString& Word : Words)
	{
		if (Lines.IsEmpty() || Lines.Last().Len() + 1 + Word.Len() > Longest) Lines.Add(Word);
		else Lines.Last() += TEXT(" ") + Word;
	}
	return Lines;
}

void AMissionHud::DrawMessages(const Game& Now, const Mission& Story)
{
	if (Now.health().down() && !Now.won() && !Now.lost())
	{
		DrawLine(TEXT("YOU ARE DOWN"), 0.35f, 0.10f, Red);
		DrawLine(TEXT("You come back with the next truck, if your friends hold on"), 0.15f, 0.04f, White);
		return;
	}
	if (Now.health().down() && !Now.won())
	{
		DrawLine(TEXT("THE HACKERS SHOT YOU"), 0.35f, 0.10f, Red);
		DrawLine(TEXT("Press R to play again"), 0.15f, 0.05f, White);
		return;
	}
	if (Story.state() != Mission::State::Playing)
	{
		const bool bWon = Story.state() == Mission::State::Won;
		DrawLine(bWon ? TEXT("LOLO IS SAVED!") : TEXT("THE HACKERS TOOK LOLO AWAY"), 0.35f, bWon ? 0.13f : 0.10f, bWon ? Green : Red);
		DrawLine(TEXT("Press R to play again"), 0.15f, 0.05f, White);
		return;
	}
	if (Now.just_found_axe())
	{
		DrawLine(TEXT("SECRET WEAPON: THE JANITOR'S AXE"), 0.48f, 0.055f, Orange);
		DrawLine(TEXT("4 to take it again"), 0.38f, 0.032f, White);
	}
	const Arrival::Phase Phase = Now.arrival().phase();
	if (Phase != Arrival::Phase::Landed || Story.wave() == 0)
	{
		DrawLine(TEXT("PROTECT LOLO!"), 0.88f, 0.06f, White);
		DrawLine(TEXT("The hackers are coming in a truck..."), 0.76f, 0.035f, White);
		if (Phase == Arrival::Phase::Aboard) DrawLine(TEXT("Get ready to jump"), 0.64f, 0.04f, Orange);
		if (Phase == Arrival::Phase::Gliding) DrawLine(TEXT("Move to steer, Shift to go down faster"), 0.64f, 0.04f, Orange);
		return;
	}
	DrawLine(FString::Printf(TEXT("WAVE %d / %d   -   HACKERS: %d"), Story.wave(), Mission::waves(), Story.hackers_left()), 0.90f, 0.04f, White);
	if (const Hacker* Boss = Story.boss()) DrawBoss(*Boss);
	if (Story.kidnapper())
	{
		DrawLine(TEXT("LOLO IS BEING KIDNAPPED!"), 0.76f, 0.07f, Red);
		DrawLine(TEXT("Stop them before the truck"), 0.64f, 0.035f, White);
	}
	else if (Story.attacked()) DrawLine(TEXT("LOLO IS UNDER ATTACK!"), 0.77f, 0.055f, Orange);
	else if (Story.truck().state() == Truck::State::Arriving) DrawLine(Story.wave() == Mission::waves() ? TEXT("The last truck is coming, with their boss") : TEXT("A truck is coming"), 0.78f, 0.045f, Orange);
	else if (Story.hackers_left() == 0) DrawLine(TEXT("Wave beaten"), 0.78f, 0.045f, Green);
}

void AMissionHud::DrawLine(const FString& Text, float Height, float Size, FLinearColor Color)
{
	DrawTextAt(Text, FVector2D(Canvas->ClipX / 2, Canvas->ClipY / 2 * (1 - Height)), Size, Color);
}

void AMissionHud::DrawTextAt(const FString& Text, FVector2D Place, float Size, FLinearColor Color)
{
	FHudText::Draw(*Canvas, Text, Place, Size, Color);
}

void AMissionHud::DrawMarker(const FString& Text, Vec3 Place, float Size, FLinearColor Color)
{
	FVector Eyes;
	FRotator Look;
	GetOwningPlayerController()->GetPlayerViewPoint(Eyes, Look);
	const FVector2D At = MarkerPlace(Look.UnrotateVector(FUnits::Place(Place) - Eyes), Canvas->ClipX / Canvas->ClipY);
	DrawTextAt(Text, FVector2D((1 + At.X) * Canvas->ClipX / 2, (1 - At.Y) * Canvas->ClipY / 2), Size, Color);
}

FVector2D AMissionHud::MarkerPlace(const FVector& Seen, double Aspect)
{
	const double Depth = FMath::Max(FMath::Abs(Seen.X), 1.0) * FMath::Tan(0.6);
	FVector2D At(Seen.Y / Depth / Aspect, Seen.Z / Depth);
	// In front, or behind the player: then on the edge of the screen, on the side to turn to.
	const double Outside = At.GetAbsMax() / Edge;
	if (Outside > 1 || Seen.X < 0) At /= FMath::Max(Outside, 0.001);
	At.Y = FMath::Min(At.Y, 0.55);
	return At;
}
