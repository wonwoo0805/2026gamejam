// TailTimePopupWidget.h
// 시간 증감 팝업 HUD. [시계 아이콘] +10s / -10s 를 띄우고 위로 떠오르며 사라지게 그림.
// GameState.OnCatchEvent를 구독해서 로컬 플레이어가 관련된 잡기만 표시.
//   내가 공격자 + 올바른 목표  -> +Amount (초록)
//   내가 공격자 + 잘못된 목표  -> -Amount (빨강, 패널티)
//   내가 피해자 + 올바른 목표  -> -Amount (빨강, 잡힘)
//   내가 피해자 + 잘못된 목표  -> +Amount (초록, 남이 나를 오타격)
// 연속으로 들어오면 새 팝업이 아래 자리에 뜨고 이전 것들이 부드럽게 위로 밀려 겹치지 않음.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "TailTimePopupWidget.generated.h"

class ATailGameState;
class ATailPlayerState;

UCLASS()
class TAILCATCHER_API UTailTimePopupWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UTailTimePopupWidget(const FObjectInitializer& ObjectInitializer);

	// 시계 아이콘 (clock_icon 텍스처 지정)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup")
	FSlateBrush ClockBrush;

	// 아이콘 크기(px)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup", meta = (ClampMin = "1"))
	float IconSize = 44.f;

	// 아이콘과 글자 사이 간격(px)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup", meta = (ClampMin = "0"))
	float IconTextGap = 8.f;

	// 글꼴 (기본 Roboto Bold 36, 검은 외곽선)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup")
	FSlateFontInfo Font;

	// + 색 / - 색
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup")
	FLinearColor GainColor = FLinearColor(0.2f, 1.f, 0.3f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup")
	FLinearColor LossColor = FLinearColor(1.f, 0.2f, 0.2f, 1.f);

	// 팝업 하나가 떠 있는 시간(초)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup", meta = (ClampMin = "0.1"))
	float Duration = 1.2f;

	// 사라질 때까지 위로 떠오르는 거리(px)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup", meta = (ClampMin = "0"))
	float RiseDistance = 80.f;

	// 이 비율 이후부터 서서히 투명해짐 (0~1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup", meta = (ClampMin = "0", ClampMax = "1"))
	float FadeStart = 0.55f;

	// 처음 뜰 때 튀어나오는 크기 배율 (1이면 효과 없음)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup", meta = (ClampMin = "1"))
	float PopScale = 1.35f;

	// 연속으로 떴을 때 한 줄 간격(px)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup", meta = (ClampMin = "0"))
	float StackSpacing = 50.f;

	// 동시에 보이는 최대 개수 (넘으면 오래된 것부터 지움)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Popup", meta = (ClampMin = "1"))
	int32 MaxPopups = 5;

	// 직접 띄우기 (아이템 등 다른 시간 변화에도 재사용). Delta>0이면 +, <0이면 -
	UFUNCTION(BlueprintCallable, Category = "Time Popup")
	void AddPopup(float DeltaSeconds);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FTimePopup
	{
		float Delta = 0.f;
		float Age = 0.f;
		float Stack = 0.f; // 현재 몇 줄 위로 밀려 있는지 (부드럽게 보간)
	};

	TArray<FTimePopup> Popups;

	// 클라에서 GameState가 늦게 복제될 수 있어서 Tick에서 바인딩될 때까지 재시도
	TWeakObjectPtr<ATailGameState> BoundGameState;
	void TryBindGameState();

	UFUNCTION()
	void HandleCatch(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget);
};
