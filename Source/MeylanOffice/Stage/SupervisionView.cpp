#include "Stage/SupervisionView.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Stage/HudText.h"

namespace
{
const FLinearColor White(1, 1, 1);
const FLinearColor Gray(0.55f, 0.55f, 0.55f);
const FLinearColor Green(0.10f, 0.90f, 0.17f);
const FLinearColor Red(1.0f, 0.07f, 0.04f);
const FLinearColor Orange(1.0f, 0.38f, 0.02f);

FString NameOf(int32 Player) { return FString::Printf(TEXT("PLAYER %d"), Player + 1); }

FString Clock(float Seconds)
{
	const int32 Whole = FMath::Max(0, FMath::CeilToInt32(Seconds));
	return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
}

void Fill(UCanvas& Canvas, FLinearColor Color, double X, double Y, double Width, double Height)
{
	FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(Width, Height), Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas.DrawItem(Tile);
}

// The ones who are there, the best first when there is a best one.
std::vector<int> InOrder(const Game& Now)
{
	if (Now.match()) return Now.match()->ranking();
	std::vector<int> All;
	for (int32 I = 0; I < static_cast<int32>(Now.players().size()); ++I)
		if (!Now.players()[I].gone()) All.push_back(I);
	return All;
}
}

FString FSupervisionView::GetNews(const Game& Now)
{
	if (Now.empty()) return TEXT("WAITING FOR THE PLAYERS");
	if (const Deathmatch* Match = Now.match())
	{
		if (Match->over()) return Match->winner() == Deathmatch::kNobody ? FString(TEXT("A DRAW")) : NameOf(Match->winner()) + TEXT(" WINS");
		if (Match->waiting()) return TEXT("DEATHMATCH   -   WAITING FOR ANOTHER PLAYER");
		return TEXT("DEATHMATCH   -   ") + Clock(Match->left());
	}
	if (const Hunt* Chase = Now.hunt())
	{
		if (Chase->over()) return Chase->ending() == Hunt::End::Held ? TEXT("LOLO HELD ON!") : TEXT("THE HACKERS TOOK LOLO AWAY");
		const TCHAR* State = Now.lolo_carried() ? TEXT("LOLO IS CARRIED TO THE TRUCK") : Chase->lolo_down() ? TEXT("LOLO IS DOWN") : Now.mission()->seen() ? TEXT("LOLO IS SEEN") : TEXT("LOLO HOLDS ON");
		return Clock(Chase->left()) + TEXT("   -   ") + State;
	}
	const Mission* Story = Now.mission();
	if (!Story) return FString();
	if (Now.won()) return TEXT("LOLO IS SAFE");
	if (Now.lost()) return TEXT("THE HACKERS WIN");
	const TCHAR* State = Story->kidnapper() ? TEXT("LOLO IS BEING KIDNAPPED") : Story->attacked() ? TEXT("LOLO IS UNDER ATTACK") : TEXT("LOLO IS SAFE");
	return FString::Printf(TEXT("WAVE %d OF %d   -   %d HACKERS LEFT   -   %s"), Story->wave(), Mission::waves(), Story->hackers_left(), State);
}

FString FSupervisionView::GetState(const Game& Now, int32 Player)
{
	const class Player& Who = Now.players()[Player];
	const Hunt* Chase = Now.hunt();
	if (Chase && Chase->is_lolo(Player)) return Now.lolo_carried() ? TEXT("LOLO, CARRIED") : Who.down() ? TEXT("LOLO, DOWN") : TEXT("LOLO");
	if (Chase && Chase->is_roro(Player)) return Who.aloft() ? FString::Printf(TEXT("RORO, JUMPS IN %d"), FMath::CeilToInt32(Chase->before_back(Player))) : FString(Who.down() ? TEXT("RORO, DOWN") : TEXT("RORO"));
	if (Who.down()) return TEXT("DOWN");
	if (Chase && Chase->carrier() == Player) return TEXT("CARRIES LOLO");
	return Chase ? TEXT("HACKER") : TEXT("");
}

void FSupervisionView::Draw(UCanvas& Canvas, const Game& Now, const Spectator& Watching)
{
	const double Half = Canvas.ClipY / 2;
	const auto Write = [&](const FString& Text, double X, double Y, float Size, FLinearColor Color, FHudText::ESide Side = FHudText::ESide::Left) {
		FHudText::Draw(Canvas, Text, FVector2D(X * Half, Y * Half), Size, Color, Side);
	};
	const double Center = Canvas.ClipX / 2 / Half;
	Write(GetNews(Now), Center, 0.10, 0.045f, Now.over() ? Orange : White, FHudText::ESide::Middle);

	// The table.
	const std::vector<int> All = InOrder(Now);
	constexpr double Left = 0.05, Top = 0.24, Wide = 1.62, Step = 0.14;
	if (!All.empty())
	{
		const bool bHunt = Now.hunt() != nullptr;
		Fill(Canvas, FLinearColor(0, 0, 0, 0.55f), Left * Half, Top * Half, Wide * Half, (0.09 + All.size() * Step) * Half);
		Write(TEXT("PLAYER"), Left + 0.04, Top + 0.045, 0.027f, Gray);
		Write(TEXT("HEALTH"), Left + 0.42, Top + 0.045, 0.027f, Gray);
		Write(TEXT("WEAPON"), Left + 0.74, Top + 0.045, 0.027f, Gray);
		Write(TEXT("KILLS"), Left + 1.21, Top + 0.045, 0.027f, Gray, FHudText::ESide::Middle);
		Write(TEXT("FALLS"), Left + 1.37, Top + 0.045, 0.027f, Gray, FHudText::ESide::Middle);
		if (bHunt) Write(TEXT("HELD"), Left + 1.53, Top + 0.045, 0.027f, Gray, FHudText::ESide::Middle);
		double Y = Top + 0.13;
		for (const int32 Number : All)
		{
			const Player& Who = Now.players()[Number];
			const bool bWatched = Watching.sees_somebody() && &Who == &Now.me();
			if (bWatched) Fill(Canvas, FLinearColor(1, 1, 1, 0.10f), Left * Half, (Y - 0.05) * Half, Wide * Half, Step * Half);
			const FString State = GetState(Now, Number);
			const float Part = Who.health().left() / Health::kFull;
			Write(NameOf(Number), Left + 0.04, Y, 0.036f, bWatched ? Orange : White);
			if (!State.IsEmpty()) Write(State, Left + 0.04, Y + 0.056, 0.027f, Who.down() && !Who.aloft() ? Red : State.Contains(TEXT("LOLO")) || State.Contains(TEXT("RORO")) ? Orange : Gray);
			Fill(Canvas, FLinearColor(0, 0, 0, 0.6f), (Left + 0.42) * Half, (Y - 0.014) * Half, 0.27 * Half, 0.028 * Half);
			if (!Who.down()) Fill(Canvas, Part > 0.6f ? Green : Part > 0.3f ? Orange : Red, (Left + 0.42) * Half, (Y - 0.014) * Half, 0.27 * Half * Part, 0.028 * Half);
			const Arsenal& Weapons = Who.arsenal();
			const FString Rounds = Weapons.spec().reach > 0 ? FString() : FString::Printf(TEXT("  %d"), Weapons.rounds());
			Write(UTF8_TO_TCHAR(Weapons.spec().name) + Rounds, Left + 0.74, Y, 0.03f, White);
			Write(UTF8_TO_TCHAR(Spectator::place(Now, Who).c_str()), Left + 0.42, Y + 0.056, 0.027f, Gray);
			const Game::Tally Done = Now.tally(static_cast<std::size_t>(Number));
			Write(FString::FromInt(Done.kills), Left + 1.21, Y, 0.034f, White, FHudText::ESide::Middle);
			Write(FString::FromInt(Done.falls), Left + 1.37, Y, 0.034f, White, FHudText::ESide::Middle);
			if (bHunt)
			{
				const Hunt& Chase = *Now.hunt();
				const float Held = Chase.is_lolo(Number) && !Chase.over() ? Hunt::kLasts - Chase.left() : Chase.held(Number);
				Write(Held < 0 ? FString(TEXT("-")) : Clock(FMath::FloorToFloat(Held)), Left + 1.53, Y, 0.03f, White, FHudText::ESide::Middle);
			}
			Y += Step;
		}
	}

	if (!Watching.sees_somebody()) return;
	static const TCHAR* const Views[] = {TEXT("THROUGH THEIR EYES"), TEXT("FROM BEHIND"), TEXT("FREE CAMERA")};
	const bool bFree = Watching.view() == Spectator::View::Free;
	Fill(Canvas, FLinearColor(0, 0, 0, 0.45f), (Center - 0.85) * Half, 1.79 * Half, 1.7 * Half, 0.19 * Half);
	Write(bFree ? FString(Views[2]) : NameOf(static_cast<int32>(&Now.me() - Now.players().data())) + TEXT("   -   ") + Views[static_cast<int32>(Watching.view())], Center, 1.84, 0.038f, Orange, FHudText::ESide::Middle);
	Write(FString(TEXT("CLICK: NEXT PLAYER     1 TO 8: THIS PLAYER     V: VIEW")) + (bFree ? TEXT("     KEYS AND MOUSE: FLY") : TEXT("")) + (Now.may_start_again() ? TEXT("     R: PLAY AGAIN") : TEXT("")), Center, 1.93, 0.028f, White, FHudText::ESide::Middle);
}
