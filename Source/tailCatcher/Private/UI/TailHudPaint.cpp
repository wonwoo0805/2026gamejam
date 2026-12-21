#include "TailHudPaint.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace TailUI
{
	FPaint::FPaint(const FGeometry& InGeo, FSlateWindowElementList& Out, int32 InLayer,
		const TMap<FName, FSlateBrush>& InArt)
		: Layer(InLayer), Geo(InGeo), Elements(Out), Art(InArt)
	{
		const FVector2f Local(Geo.GetLocalSize());
		Scale = FMath::Max(0.001f, FMath::Min(Local.X / 1600.f, Local.Y / 900.f));
		Width = Local.X / Scale;
		Height = Local.Y / Scale;
	}

	void FPaint::Box(const FSlateBrush& Brush, float X, float Y, float W, float H, FLinearColor Tint)
	{
		if (W <= 0 || H <= 0) return;
		FSlateDrawElement::MakeBox(Elements, ++Layer,
			Geo.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(Scale, FVector2f(X, Y) * Scale)),
			&Brush, ESlateDrawEffect::None, Tint);
	}

	void FPaint::Image(FName Name, float X, float Y, float W, float H, FLinearColor Tint)
	{
		if (const FSlateBrush* Brush = Art.Find(Name)) Box(*Brush, X, Y, W, H, Tint);
	}

	void FPaint::Shade(FLinearColor Tint)
	{
		Box(*FCoreStyle::Get().GetBrush("WhiteBrush"), 0, 0, Width, Height, Tint);
	}

	void FPaint::Text(const FString& Value, float CenterX, float CenterY, int32 Size, FLinearColor Tint, float MaxWidth)
	{
		if (Value.IsEmpty()) return;
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", Size);
		const FVector2f Extent(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Font));
		const float Fit = FMath::Min(1.f, MaxWidth / FMath::Max(Extent.X, 1.f));
		const FVector2f Origin = FVector2f(CenterX, CenterY) - Extent * (0.5f * Fit);
		FSlateDrawElement::MakeText(Elements, ++Layer,
			Geo.ToPaintGeometry(Extent, FSlateLayoutTransform(Scale * Fit, Origin * Scale)),
			Value, Font, ESlateDrawEffect::None, Tint);
	}

	void FPaint::Arc(float X, float Y, float Radius, float Fraction, FLinearColor Tint, float Thickness)
	{
		if (Fraction <= 0.f) return;
		TArray<FVector2f> Points;
		const int32 Segments = FMath::Clamp(FMath::CeilToInt(Fraction * 64.f), 1, 64);
		Points.Reserve(Segments + 1);
		for (int32 I = 0; I <= Segments; ++I)
		{
			const float Angle = UE_TWO_PI * Fraction * I / Segments;
			Points.Add(FVector2f(X + Radius * FMath::Sin(Angle), Y - Radius * FMath::Cos(Angle)) * Scale);
		}
		FSlateDrawElement::MakeLines(Elements, ++Layer, Geo.ToPaintGeometry(), MoveTemp(Points),
			ESlateDrawEffect::None, Tint, true, Thickness * Scale);
	}

	void FPaint::Arrow(float X, float Y, float Radians, FLinearColor Tint)
	{
		const FVector2f D(FMath::Sin(Radians), -FMath::Cos(Radians));
		const FVector2f N(-D.Y, D.X);
		const FVector2f Center(X, Y);
		TArray<FVector2f> Points = { (Center - D * 7.f - N * 11.f) * Scale, (Center + D * 10.f) * Scale,
			(Center - D * 7.f + N * 11.f) * Scale };
		FSlateDrawElement::MakeLines(Elements, ++Layer, Geo.ToPaintGeometry(), MoveTemp(Points),
			ESlateDrawEffect::None, Tint, true, 5.f * Scale);
	}

	void FPaint::Badge(float X, float Y, float W, int32 Number, FLinearColor Color)
	{
		const float S = W / 84.f;
		Color.A = 1.f;
		Image("Badge", X, Y, W, 78 * S, Color);
		Image("Gloss", X + 7 * S, Y + 5 * S, 44 * S, 68 * S);
		const FLinearColor Contrast = Color.GetLuminance() > 0.39f ? Ink : FLinearColor::White;
		if (Number >= 0 && Number < 99)
		{
			const int32 Bib = Number + 1;
			Image(FName(TEXT("Bib"), Bib / 10 + 1), X + 11 * S, Y + 6 * S, 32 * S, 57 * S, Contrast);
			Image(FName(TEXT("Bib"), Bib % 10 + 1), X + 39 * S, Y + 6 * S, 32 * S, 57 * S, Contrast);
		}
		else
		{
			Text(Number < 0 ? TEXT("--") : FString::FromInt(Number + 1), X + W / 2, Y + 34 * S,
				FMath::Max(1, FMath::RoundToInt(27 * S)), Contrast, 72 * S);
		}
		Image("Underline", X + 15 * S, Y + 61 * S, 53 * S, 5 * S, Contrast);
	}

	void FPaint::Timer(float X, float Y, int32 Seconds, bool bWarning)
	{
		const FString Value = FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60);
		const float Step = 118.f / (Value.Len() - 0.56f);
		const FLinearColor Tint = bWarning ? Coral : FLinearColor::White;
		for (TCHAR C : Value)
		{
			const bool bColon = C == ':';
			const float W = Step * (bColon ? 0.44f : 1.f);
			Image(bColon ? FName("Colon") : FName(TEXT("Digit"), C - '0' + 1), X - W * 0.06f,
				Y, W * 1.12f, 63, Tint);
			X += W;
		}
	}
}
