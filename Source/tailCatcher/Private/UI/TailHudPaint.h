#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"

class FSlateWindowElementList;
struct FGeometry;

namespace TailUI
{
	inline const FLinearColor Cream = FColor(255, 247, 219);
	inline const FLinearColor Ink = FColor(16, 45, 46);
	inline const FLinearColor Gold = FColor(255, 205, 76);
	inline const FLinearColor Mint = FColor(109, 228, 193);
	inline const FLinearColor Sage = FColor(185, 208, 191);
	inline const FLinearColor Coral = FColor(255, 121, 90);

	// Coordinates use the artwork's 1600 x 900 units. Extra space stays available
	// on the long axis so corner anchors and the aiming point follow the viewport.
	struct FPaint
	{
		FPaint(const FGeometry& InGeo, FSlateWindowElementList& Out, int32 InLayer,
			const TMap<FName, FSlateBrush>& InArt);

		float Width, Height;
		int32 Layer;
		float GetScale() const { return Scale; }

		void Image(FName Name, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);
		void Box(const FSlateBrush& Brush, float X, float Y, float W, float H, FLinearColor Tint);
		void Shade(FLinearColor Tint);
		void Text(const FString& Value, float CenterX, float CenterY, int32 Size, FLinearColor Tint, float MaxWidth);
		void Arc(float X, float Y, float Radius, float Fraction, FLinearColor Tint, float Thickness);
		void Arrow(float X, float Y, float Radians, FLinearColor Tint);
		void Badge(float X, float Y, float W, int32 Number, FLinearColor Color);
		void Timer(float X, float Y, int32 Seconds, bool bWarning);

	private:
		const FGeometry& Geo;
		FSlateWindowElementList& Elements;
		const TMap<FName, FSlateBrush>& Art;
		float Scale;
	};
}
