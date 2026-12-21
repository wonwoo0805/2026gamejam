// TailTimePopupWidget.cpp
#include "UI/TailTimePopupWidget.h"

#include "Game/TailGameState.h"
#include "Player/TailPlayerState.h"
#include "Engine/World.h"
#include "Engine/Font.h"
#include "UObject/ConstructorHelpers.h"
#include "Rendering/DrawElements.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"

UTailTimePopupWidget::UTailTimePopupWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ClockBrush.ImageSize = FVector2D(64.f, 64.f);

	// 기본 글꼴: 엔진 Roboto Bold 36 + 검은 외곽선
	if (!IsRunningDedicatedServer())
	{
		static ConstructorHelpers::FObjectFinder<UObject> RobotoFont(TEXT("/Engine/EngineFonts/Roboto"));
		Font = FSlateFontInfo(RobotoFont.Object, 36, FName("Bold"));
		Font.OutlineSettings.OutlineSize = 2;
		Font.OutlineSettings.OutlineColor = FLinearColor::Black;
	}
}

void UTailTimePopupWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// 클릭을 가로채지 않게
	SetVisibility(ESlateVisibility::HitTestInvisible);
	TryBindGameState();
}

void UTailTimePopupWidget::NativeDestruct()
{
	if (ATailGameState* GS = BoundGameState.Get())
	{
		GS->OnCatchEvent.RemoveDynamic(this, &UTailTimePopupWidget::HandleCatch);
	}
	BoundGameState.Reset();
	Super::NativeDestruct();
}

void UTailTimePopupWidget::TryBindGameState()
{
	if (BoundGameState.IsValid())
	{
		return;
	}
	const UWorld* World = GetWorld();
	ATailGameState* GS = World ? World->GetGameState<ATailGameState>() : nullptr;
	if (GS)
	{
		GS->OnCatchEvent.AddUniqueDynamic(this, &UTailTimePopupWidget::HandleCatch);
		BoundGameState = GS;
	}
}

void UTailTimePopupWidget::HandleCatch(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget)
{
	const ATailPlayerState* MyPS = GetOwningPlayerState<ATailPlayerState>();
	if (!MyPS)
	{
		return;
	}

	const float Mag = FMath::Abs(Amount);
	if (Attacker == MyPS)
	{
		// 맞게 잡으면 얻고, 잘못 잡으면 잃음
		AddPopup(bCorrectTarget ? Mag : -Mag);
	}
	else if (Victim == MyPS)
	{
		// 제대로 잡히면 잃고, 남이 나를 잘못 잡으면 얻음
		AddPopup(bCorrectTarget ? -Mag : Mag);
	}
}

void UTailTimePopupWidget::AddPopup(float DeltaSeconds)
{
	if (FMath::IsNearlyZero(DeltaSeconds))
	{
		return;
	}

	FTimePopup P;
	P.Delta = DeltaSeconds;
	Popups.Add(P);

	while (Popups.Num() > FMath::Max(1, MaxPopups))
	{
		Popups.RemoveAt(0);
	}
}

void UTailTimePopupWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	TryBindGameState();

	// 나이 증가 + 만료 제거
	for (int32 i = Popups.Num() - 1; i >= 0; --i)
	{
		Popups[i].Age += InDeltaTime;
		if (Popups[i].Age >= Duration)
		{
			Popups.RemoveAt(i);
		}
	}

	// 줄 위치: 가장 최근 것 = 0줄, 그 전 것 = 1줄 ... 로 부드럽게 이동
	const int32 Num = Popups.Num();
	for (int32 i = 0; i < Num; ++i)
	{
		const float TargetStack = (float)(Num - 1 - i);
		Popups[i].Stack = FMath::FInterpTo(Popups[i].Stack, TargetStack, InDeltaTime, 15.f);
	}
}

namespace TailTimePopup
{
	static FString MakeLabel(float Delta)
	{
		const float Mag = FMath::Abs(Delta);
		const TCHAR* Sign = Delta > 0.f ? TEXT("+") : TEXT("-");
		const int32 Rounded = FMath::RoundToInt(Mag);
		// 정수면 "+10s", 소수면 "+2.5s"
		if (FMath::IsNearlyEqual(Mag, (float)Rounded, 0.05f))
		{
			return FString::Printf(TEXT("%s%ds"), Sign, Rounded);
		}
		return FString::Printf(TEXT("%s%.1fs"), Sign, Mag);
	}
}

int32 UTailTimePopupWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 MaxLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements,
		LayerId, InWidgetStyle, bParentEnabled);

	if (Popups.Num() == 0 || !FSlateApplication::IsInitialized())
	{
		return MaxLayer;
	}

	const TSharedRef<FSlateFontMeasure> FontMeasure =
		FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	// 기준점: 위젯 중앙. 여기서 위로 떠오름
	const FVector2D Base = AllottedGeometry.GetLocalSize() * 0.5;
	const int32 IconLayer = LayerId + 1;
	const int32 TextLayer = LayerId + 2;
	const float SafeDuration = FMath::Max(0.1f, Duration);

	for (const FTimePopup& P : Popups)
	{
		const float T = FMath::Clamp(P.Age / SafeDuration, 0.f, 1.f);

		// 위로 떠오름 (처음 빠르고 끝에 느려짐)
		const float Rise = RiseDistance * (1.f - FMath::Square(1.f - T));

		// 처음 0.15초 동안 PopScale -> 1 로 줄어들며 튀어나오는 느낌
		const float PopT = FMath::Clamp(P.Age / 0.15f, 0.f, 1.f);
		const float Scale = FMath::Lerp(PopScale, 1.f, PopT);

		// 페이드 인(0.08초) / FadeStart 이후 페이드 아웃
		float Alpha = FMath::Clamp(P.Age / 0.08f, 0.f, 1.f);
		if (T > FadeStart)
		{
			Alpha *= 1.f - (T - FadeStart) / FMath::Max(0.01f, 1.f - FadeStart);
		}
		if (Alpha <= 0.f)
		{
			continue;
		}

		const FString Label = TailTimePopup::MakeLabel(P.Delta);
		const FVector2D TextSize = FontMeasure->Measure(Label, Font);
		const float RowH = FMath::Max(IconSize, (float)TextSize.Y);
		const float RowW = IconSize + IconTextGap + (float)TextSize.X;

		// 행 중심 -> 좌상단 (배율 포함)
		const FVector2D Center(Base.X, Base.Y - Rise - P.Stack * StackSpacing);
		const FVector2D TopLeft = Center - FVector2D(RowW, RowH) * Scale * 0.5f;

		FLinearColor TextColor = P.Delta > 0.f ? GainColor : LossColor;
		TextColor.A *= Alpha;
		const FLinearColor IconTint(1.f, 1.f, 1.f, Alpha);

		// 아이콘
		const FVector2D IconPos = TopLeft + FVector2D(0.f, (RowH - IconSize) * 0.5f) * Scale;
		FSlateDrawElement::MakeBox(OutDrawElements, IconLayer,
			AllottedGeometry.ToPaintGeometry(FVector2D(IconSize, IconSize), FSlateLayoutTransform(Scale, IconPos)),
			&ClockBrush, ESlateDrawEffect::None, IconTint);

		// 글자
		const FVector2D TextPos = TopLeft + FVector2D(IconSize + IconTextGap, (RowH - (float)TextSize.Y) * 0.5f) * Scale;
		FSlateDrawElement::MakeText(OutDrawElements, TextLayer,
			AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Scale, TextPos)),
			Label, Font, ESlateDrawEffect::None, TextColor);
	}

	return FMath::Max(MaxLayer, TextLayer);
}
