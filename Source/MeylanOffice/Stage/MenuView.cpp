#include "Stage/MenuView.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Stage/HudText.h"

namespace
{
const FLinearColor White(1, 1, 1);
const FLinearColor Gold(1.0f, 0.46f, 0.01f);
const FLinearColor Dim(0.55f, 0.55f, 0.55f);
const FLinearColor Locked(0.20f, 0.21f, 0.23f);

// All the lengths are parts of half the height of the screen.
constexpr double Left = 0.16;
constexpr double Wide = 1.25;
constexpr double Step = 0.135;
constexpr double Tall = 0.12;
constexpr double ValueLeft = 0.62;  // from the left of a line
constexpr double BarWide = 0.40;

void Fill(UCanvas& Canvas, const FBox2D& Place, FLinearColor Color)
{
	FCanvasTileItem Tile(Place.Min, Place.GetSize(), Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas.DrawItem(Tile);
}
}

FBox2D FMenuView::LinePlace(int32 Line, const Menu& Shown, FVector2D Screen)
{
	const double Half = Screen.Y / 2, First = Shown.page() == Menu::Page::Title ? 1.02 : Shown.page() == Menu::Page::Pause ? 0.76 : 0.66;
	const FVector2D Corner(Half * Left, Half * (First + Line * Step));
	return FBox2D(Corner, Corner + FVector2D(Wide, Tall) * Half);
}

FBox2D FMenuView::BarPlace(int32 Line, const Menu& Shown, FVector2D Screen)
{
	const FBox2D Place = LinePlace(Line, Shown, Screen);
	const double Half = Screen.Y / 2, Middle = Place.GetCenter().Y, X = Place.Min.X + ValueLeft * Half;
	return FBox2D(FVector2D(X, Middle - 0.012 * Half), FVector2D(X + BarWide * Half, Middle + 0.012 * Half));
}

int32 FMenuView::LineAt(FVector2D Mouse, const Menu& Shown, FVector2D Screen)
{
	const int32 Count = static_cast<int32>(Shown.lines().size());
	for (int32 I = 0; I < Count; ++I)
		if (LinePlace(I, Shown, Screen).IsInside(Mouse)) return I;
	return -1;
}

float FMenuView::PartAt(FVector2D Mouse, int32 Line, const Menu& Shown, FVector2D Screen)
{
	const FBox2D Bar = BarPlace(Line, Shown, Screen);
	return FMath::Clamp((Mouse.X - Bar.Min.X) / Bar.GetSize().X, 0.0, 1.0);
}

void FMenuView::Draw(UCanvas& Canvas, const Menu& Shown, const FString& News)
{
	const FVector2D Screen(Canvas.ClipX, Canvas.ClipY);
	const double Half = Screen.Y / 2;
	if (Shown.page() != Menu::Page::Title) Fill(Canvas, FBox2D(FVector2D::ZeroVector, Screen), FLinearColor(0, 0, 0, 0.45f));
	// Darker behind the lines, fading to the right.
	constexpr int32 Strips = 80;
	for (int32 I = 0; I < Strips; ++I) Fill(Canvas, FBox2D(FVector2D::ZeroVector, FVector2D(Half * (0.9 + 0.8 * I / Strips), Screen.Y)), FLinearColor(0, 0.004f, 0.01f, 0.017f));

	if (Shown.page() == Menu::Page::Title) DrawTitle(Canvas);
	else FHudText::Draw(Canvas, Shown.page() == Menu::Page::Pause ? TEXT("PAUSE") : Shown.page() == Menu::Page::Options ? TEXT("OPTIONS") : TEXT("MULTIPLAYER"), FVector2D(Half * (Left + 0.04), Half * 0.44), 0.13f, Gold, FHudText::ESide::Left);

	const std::vector<Menu::Line> Lines = Shown.lines();
	for (int32 I = 0; I < static_cast<int32>(Lines.size()); ++I)
	{
		const Menu::Line& Line = Lines[I];
		const FBox2D Place = LinePlace(I, Shown, Screen);
		const bool bChosen = I == Shown.chosen();
		const double Middle = Place.GetCenter().Y;
		if (bChosen)
		{
			Fill(Canvas, Place, FLinearColor(1, 1, 1, 0.10f));
			Fill(Canvas, FBox2D(Place.Min, FVector2D(Place.Min.X + 0.012 * Half, Place.Max.Y)), Gold);
		}
		const FLinearColor Color = Line.locked ? Locked : bChosen ? White : Dim;
		FHudText::Draw(Canvas, UTF8_TO_TCHAR(Line.name.c_str()), FVector2D(Place.Min.X + 0.05 * Half, Middle), 0.055f, Color, FHudText::ESide::Left);
		if (Line.value.empty()) continue;
		const FString Value = UTF8_TO_TCHAR(Line.value.c_str());
		if (Line.locked) DrawLocked(Canvas, Value, FVector2D(Place.Min.X + ValueLeft * Half, Middle));
		else if (Line.part)
		{
			const FBox2D Bar = BarPlace(I, Shown, Screen);
			const double End = FMath::Lerp(Bar.Min.X, Bar.Max.X, static_cast<double>(*Line.part));
			Fill(Canvas, Bar, FLinearColor(1, 1, 1, 0.18f));
			Fill(Canvas, FBox2D(Bar.Min, FVector2D(End, Bar.Max.Y)), bChosen ? Gold : Dim);
			Fill(Canvas, FBox2D(FVector2D(End - 0.01 * Half, Middle - 0.032 * Half), FVector2D(End + 0.01 * Half, Middle + 0.032 * Half)), Color);
			FHudText::Draw(Canvas, Value, FVector2D(Place.Max.X - 0.03 * Half, Middle), 0.045f, Color, FHudText::ESide::Right);
		}
		else FHudText::Draw(Canvas, bChosen && Line.kind != Menu::Line::Kind::Address ? TEXT("<  ") + Value + TEXT("  >") : Value, FVector2D(Place.Min.X + (ValueLeft + BarWide / 2) * Half, Middle), 0.05f, bChosen ? Gold : Color);
	}
	if (!News.IsEmpty()) FHudText::Draw(Canvas, News, FVector2D(Half * (Left + 0.05), Half * 1.78), 0.045f, Gold, FHudText::ESide::Left);
	const TCHAR* Help = Shown.page() == Menu::Page::Title ? TEXT("Mouse, or arrows and Enter") : TEXT("Mouse, or arrows and Enter.  Escape: back");
	FHudText::Draw(Canvas, Help, FVector2D(Half * (Left + 0.05), Half * 1.90), 0.032f, Dim, FHudText::ESide::Left);
}

// A padlock, then the reason.
void FMenuView::DrawLocked(UCanvas& Canvas, const FString& Why, FVector2D Left)
{
	const double Half = Canvas.ClipY / 2;
	const auto Part = [&](double X, double Y, double Wide, double High) {
		const FVector2D Corner = Left + FVector2D(X, Y) * Half;
		Fill(Canvas, FBox2D(Corner, Corner + FVector2D(Wide, High) * Half), Locked);
	};
	Part(0, -0.006, 0.044, 0.034);
	Part(0.007, -0.030, 0.006, 0.024);
	Part(0.031, -0.030, 0.006, 0.024);
	Part(0.007, -0.036, 0.030, 0.006);
	FHudText::Draw(Canvas, Why, Left + FVector2D(0.075 * Half, 0), 0.042f, Locked, FHudText::ESide::Left);
}

void FMenuView::DrawTitle(UCanvas& Canvas)
{
	const double Half = Canvas.ClipY / 2;
	const FVector2D Corner(Half * (Left + 0.04), Half * 0.40);
	FHudText::Draw(Canvas, TEXT("PROTECT"), Corner, 0.21f, White, FHudText::ESide::Left);
	FHudText::Draw(Canvas, TEXT("LOLO"), Corner + FVector2D(0, Half * 0.28), 0.27f, Gold, FHudText::ESide::Left);
	FHudText::Draw(Canvas, TEXT("MEYLAN OFFICE UNDER ATTACK"), Corner + FVector2D(Half * 0.01, Half * 0.49), 0.045f, White, FHudText::ESide::Left);

	const UTexture2D* Poster = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Textures/menu/wanted"));
	if (!Poster || !Poster->GetResource() || Canvas.ClipX < Half * 2.6) return;  // no room for it
	const double Height = Half * 1.45;
	const FVector2D Size(Height * Poster->GetSizeX() / Poster->GetSizeY(), Height);
	FCanvasTileItem Tile(FVector2D(Canvas.ClipX - Half * 0.28 - Size.X, Half * 0.27), Poster->GetResource(), Size, White);
	Tile.BlendMode = SE_BLEND_Translucent;
	Tile.PivotPoint = FVector2D(0.5, 0.5);
	Tile.Rotation = FRotator(0, 3, 0);
	Canvas.DrawItem(Tile);
}
