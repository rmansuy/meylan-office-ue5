#include "Stage/MissionHud.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Stage/HudText.h"
#include "Stage/MenuDesk.h"
#include "Stage/MenuView.h"
#include "Stage/MissionActor.h"
#include "Stage/Units.h"

namespace
{
const FLinearColor White(1, 1, 1);
const FLinearColor Green(0.10f, 0.90f, 0.17f);
const FLinearColor Red(1.0f, 0.07f, 0.04f);
const FLinearColor Orange(1.0f, 0.38f, 0.02f);
const FLinearColor Blue(0.10f, 0.42f, 1.0f);
constexpr float Edge = 0.88f;  // the markers stay inside this part of the screen
}

void AMissionHud::DrawHUD()
{
	Super::DrawHUD();
	const Game* Now = nullptr;
	const UMenuDesk* Desk = nullptr;
	const Ride* Leaving = nullptr;
	FString Words, News;
	for (const AMissionActor* Actor : TActorRange<AMissionActor>(GetWorld()))
	{
		Now = Actor->GetGame();
		Words = Actor->GetWords();
		News = Actor->GetNews();
		Desk = Actor->GetDesk();
		Leaving = &Actor->GetRide();
	}
	if (!Now || !Canvas) return;
	if (Desk && Desk->IsOpen())
	{
		FMenuView::Draw(*Canvas, Desk->GetMenu(), News);
		return;
	}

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
	if (!Now->won() && !Now->lost())
	{
		DrawWeapon(Now->arsenal());
		DrawGrenades(Now->grenades());
		DrawHealth(Now->health());
		DrawPickup(*Now);
	}
	DrawMessages(*Now, *Story);
	if (Leaving) DrawDark(Leaving->dark());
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
	static const TCHAR* const Names[] = {TEXT("FIRST AID KIT"), TEXT("AMMUNITION"), TEXT("BULLETPROOF VEST"), TEXT("GRENADES")};
	static const TCHAR* const Given[] = {TEXT("HEALTH RESTORED"), TEXT("AMMUNITION FOUND"), TEXT("VEST ON"), TEXT("2 MORE GRENADES")};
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
