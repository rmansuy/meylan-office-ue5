#include "Stage/HudText.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"

void FHudText::Draw(UCanvas& Canvas, const FString& Text, FVector2D Place, float Size, FLinearColor Color, ESide Side)
{
	// The font wants the size of the whole line, in points.
	const float Points = Size * Canvas.ClipY / 2 / 0.95f;
	const UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	FCanvasTextItem Item(Place, FText::FromString(Text), Font, Color);
	Item.SlateFontInfo = FSlateFontInfo(Font, Points, TEXT("Bold"));
	Item.bCentreY = true;
	Item.bCentreX = Side == ESide::Middle;
	if (Side == ESide::Right)
	{
		// Measured by drawing it once, unseen.
		FCanvasTextItem Unseen = Item;
		Unseen.SetColor(FLinearColor::Transparent);
		Canvas.DrawItem(Unseen);
		Item.Position.X -= Unseen.DrawnSize.X;
	}
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.7f), FVector2D(1, 1) * FMath::Max(1.0f, Points * 0.07f));
	Canvas.DrawItem(Item);
}
