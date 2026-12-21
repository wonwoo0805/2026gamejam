// TailChainRingWidget.h
// 꼬리 순서 원형 UI. 모든 플레이어를 원형(위쪽부터 시계방향)으로 그리고
// 생존자 -> 다음 생존자로 화살표를 잇는다. 매 프레임 GameState.ChainOrder를 읽어서 그림.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "TailChainRingWidget.generated.h"

UCLASS()
class TAILCATCHER_API UTailChainRingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UTailChainRingWidget(const FObjectInitializer& ObjectInitializer);

	// 점 모양. 기본값은 텍스처 없이 동그라미(RoundedBox). 텍스처를 넣고 싶으면 Image만 지정.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring")
	FSlateBrush DotBrush;

	// 원 반지름(px). 0이면 위젯 크기에 맞춰 자동.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring", meta = (ClampMin = "0"))
	float Radius = 0.f;

	// 기본 점 지름(px)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring", meta = (ClampMin = "1"))
	float DotSize = 22.f;

	// 나 / 내 목표 점 크기 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring", meta = (ClampMin = "1"))
	float HighlightScale = 1.6f;

	// 강조 테두리 두께(px)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring", meta = (ClampMin = "0"))
	float OutlineThickness = 4.f;

	// 나 테두리 색
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring")
	FLinearColor SelfOutlineColor = FLinearColor::White;

	// 내 목표 테두리 색
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring")
	FLinearColor TargetOutlineColor = FLinearColor(1.f, 0.15f, 0.15f, 1.f);

	// 탈락자 색
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring")
	FLinearColor DeadColor = FLinearColor(0.35f, 0.35f, 0.35f, 0.8f);

	// 화살표 색 / 두께 / 화살촉 길이 / 점과의 간격
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring")
	FLinearColor ArrowColor = FLinearColor(1.f, 1.f, 1.f, 0.85f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring", meta = (ClampMin = "0.5"))
	float ArrowThickness = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring", meta = (ClampMin = "0"))
	float ArrowHeadLength = 9.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Ring", meta = (ClampMin = "0"))
	float ArrowGap = 4.f;

protected:
	virtual void NativeConstruct() override;

	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
