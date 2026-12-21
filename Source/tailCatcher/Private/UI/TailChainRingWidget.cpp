// TailChainRingWidget.cpp
#include "UI/TailChainRingWidget.h"

#include "Game/TailGameState.h"
#include "Player/TailPlayerState.h"
#include "Engine/World.h"
#include "Rendering/DrawElements.h"
#include "Misc/EngineVersionComparison.h"

// MakeLines 점 타입: 5.2부터 FVector2f
#if UE_VERSION_OLDER_THAN(5, 2, 0)
using FRingLinePoint = FVector2D;
#else
using FRingLinePoint = FVector2f;
#endif

UTailChainRingWidget::UTailChainRingWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 텍스처 없이 동그라미로 그려지도록 기본 브러시 설정
	DotBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	DotBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	DotBrush.TintColor = FSlateColor(FLinearColor::White);
}

void UTailChainRingWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// 클릭을 가로채지 않게
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

namespace TailChainRing
{
	static void DrawDot(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo,
		const FSlateBrush* Brush, const FVector2D& Center, float Diameter, const FLinearColor& Color)
	{
		const FVector2D Size(Diameter, Diameter);
		const FVector2D TopLeft = Center - Size * 0.5;
		FSlateDrawElement::MakeBox(Out, Layer,
			Geo.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)),
			Brush, ESlateDrawEffect::None, Color);
	}

	static void DrawArrow(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo,
		const FVector2D& From, const FVector2D& To, const FLinearColor& Color, float Thickness, float HeadLen)
	{
		const FVector2D Dir = (To - From).GetSafeNormal();
		if (Dir.IsNearlyZero())
		{
			return;
		}
		const FVector2D Perp(-Dir.Y, Dir.X);

		TArray<FRingLinePoint> Shaft;
		Shaft.Add(FRingLinePoint(From));
		Shaft.Add(FRingLinePoint(To));
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Shaft,
			ESlateDrawEffect::None, Color, true, Thickness);

		// 화살촉: 끝점에서 뒤쪽으로 두 갈래
		const FVector2D Back = To - Dir * HeadLen;
		TArray<FRingLinePoint> Head;
		Head.Add(FRingLinePoint(Back + Perp * HeadLen * 0.6));
		Head.Add(FRingLinePoint(To));
		Head.Add(FRingLinePoint(Back - Perp * HeadLen * 0.6));
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Head,
			ESlateDrawEffect::None, Color, true, Thickness);
	}
}

int32 UTailChainRingWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 MaxLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements,
		LayerId, InWidgetStyle, bParentEnabled);

	const UWorld* World = GetWorld();
	ATailGameState* GS = World ? World->GetGameState<ATailGameState>() : nullptr;
	if (!GS)
	{
		return MaxLayer;
	}

	const TArray<TObjectPtr<ATailPlayerState>>& Order = GS->ChainOrder;
	const int32 Num = Order.Num();
	if (Num == 0)
	{
		return MaxLayer;
	}

	ATailPlayerState* MyPS = GetOwningPlayerState<ATailPlayerState>();
	const APlayerState* MyTarget = MyPS ? MyPS->GetTargetPlayerState() : nullptr;

	const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
	const FVector2D Center = LocalSize * 0.5;
	const float BigDot = DotSize * HighlightScale;
	const float OuterDot = BigDot + OutlineThickness * 2.f;
	const float UseRadius = Radius > 0.f
		? Radius
		: FMath::Max(1.f, (float)FMath::Min(LocalSize.X, LocalSize.Y) * 0.5f - OuterDot * 0.5f);

	// 1) 위치/크기/생존 계산
	TArray<FVector2D> Pos;
	TArray<float> Diam;
	TArray<int32> AliveIdx;
	Pos.SetNum(Num);
	Diam.SetNum(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		// 위쪽(-90도)부터 시계방향 (화면 Y가 아래로 증가하므로 각도 증가 = 시계방향)
		const float Angle = FMath::DegreesToRadians(-90.f + 360.f * (float)i / (float)Num);
		Pos[i] = Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * UseRadius;

		ATailPlayerState* PS = Order[i];
		const bool bHighlight = PS && (PS == MyPS || PS == MyTarget);
		Diam[i] = bHighlight ? BigDot : DotSize;

		if (PS && PS->IsAlive())
		{
			AliveIdx.Add(i);
		}
	}

	const int32 ArrowLayer = LayerId + 1;
	const int32 OutlineLayer = LayerId + 2;
	const int32 DotLayer = LayerId + 3;

	// 2) 화살표: 생존자 -> 다음 생존자 (탈락자 건너뜀)
	const int32 AliveCount = AliveIdx.Num();
	if (AliveCount >= 2)
	{
		for (int32 k = 0; k < AliveCount; ++k)
		{
			const int32 A = AliveIdx[k];
			const int32 B = AliveIdx[(k + 1) % AliveCount];
			const FVector2D Dir = (Pos[B] - Pos[A]).GetSafeNormal();
			FVector2D From = Pos[A] + Dir * (Diam[A] * 0.5f + ArrowGap);
			FVector2D To = Pos[B] - Dir * (Diam[B] * 0.5f + ArrowGap);

			// 2명 남으면 왕복 화살표가 겹치므로 옆으로 살짝 벌림
			if (AliveCount == 2)
			{
				const FVector2D Side = FVector2D(-Dir.Y, Dir.X) * (ArrowThickness + 3.f);
				From += Side;
				To += Side;
			}

			if (FVector2D::DotProduct(To - From, Dir) > ArrowHeadLength)
			{
				TailChainRing::DrawArrow(OutDrawElements, ArrowLayer, AllottedGeometry,
					From, To, ArrowColor, ArrowThickness, ArrowHeadLength);
			}
		}
	}

	// 3) 점 (+ 나/목표 테두리)
	for (int32 i = 0; i < Num; ++i)
	{
		ATailPlayerState* PS = Order[i];
		const bool bAlive = PS && PS->IsAlive();
		const FLinearColor Color = bAlive ? PS->GetDisplayColor() : DeadColor;

		if (PS && OutlineThickness > 0.f)
		{
			if (PS == MyPS)
			{
				TailChainRing::DrawDot(OutDrawElements, OutlineLayer, AllottedGeometry, &DotBrush,
					Pos[i], Diam[i] + OutlineThickness * 2.f, SelfOutlineColor);
			}
			else if (PS == MyTarget)
			{
				TailChainRing::DrawDot(OutDrawElements, OutlineLayer, AllottedGeometry, &DotBrush,
					Pos[i], Diam[i] + OutlineThickness * 2.f, TargetOutlineColor);
			}
		}

		TailChainRing::DrawDot(OutDrawElements, DotLayer, AllottedGeometry, &DotBrush,
			Pos[i], Diam[i], Color);
	}

	return FMath::Max(MaxLayer, DotLayer);
}
