#include "AI/BTService_EvaluateActions.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "DrawDebugHelpers.h"
#include "AI/TailAITypes.h"

UBTService_EvaluateActions::UBTService_EvaluateActions()
{
	NodeName = TEXT("Evaluate Tail Actions");
	Interval = 0.2f;
	RandomDeviation = 0.05f;

	// 에디터 드롭다운에 맞는 타입만 뜨게 필터링
	CurrentActionKey.AddEnumFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_EvaluateActions, CurrentActionKey), StaticEnum<ETailBotAction>());
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_EvaluateActions, TargetActorKey), AActor::StaticClass());
	ChaserActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_EvaluateActions, ChaserActorKey), AActor::StaticClass());
	VendingMachineKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_EvaluateActions, VendingMachineKey), AActor::StaticClass());
}

void UBTService_EvaluateActions::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		CurrentActionKey.ResolveSelectedKey(*BBAsset);
		TargetActorKey.ResolveSelectedKey(*BBAsset);
		ChaserActorKey.ResolveSelectedKey(*BBAsset);
		VendingMachineKey.ResolveSelectedKey(*BBAsset);
	}
}

void UBTService_EvaluateActions::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	AAIController* AICon = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* SelfPawn = AICon ? AICon->GetPawn() : nullptr;
	if (!SelfPawn || !BB) return;

	// TODO: ATailCharacter / ATailPlayerState 캐스팅 후 생존, 스턴, 캐스팅 상태 체크
	// if (!PS->IsAlive() || Char->IsStunned() || Char->IsCasting()) return;

	const float RemainingTime = 60.f; // TODO: PS->GetRemainingTime()
	const bool bHasItem = false;      // TODO: PS->GetCurrentItem() != nullptr

	// 1. 주변 인지 (TODO: 아래 3개는 GameMode/World 스캔 함수로 채우기)
	// - Target: 시야 내 + 투명 아님 + GetDisplayColor() == 내 목표의 진짜 색깔
	// - Chaser: GameMode에서 진짜 추격자 조회 후, 거리 < DangerRange && 나를 향해 이동 중(Dot > 0.5)
	// - Vending: 쿨타임 안 돈 자판기 중 가장 가까운 것
	AActor* PerceivedTarget = nullptr;
	AActor* ThreatChaser = nullptr;
	AActor* BestVending = nullptr;

	// 2. 행동별 점수 계산
	float FleeScore    = CalcFleeScore(SelfPawn, ThreatChaser, RemainingTime);
	float ChaseScore   = CalcChaseScore(SelfPawn, PerceivedTarget);
	float VendingScore = CalcVendingScore(SelfPawn, BestVending, RemainingTime, FleeScore, bHasItem);
	float RoamScore    = 0.2f;

	// 3. 아이템은 이동 판단과 별개로 조건 맞으면 바로 사용
	if (bHasItem)
	{
		TryUseHeldItem(SelfPawn, PerceivedTarget, ThreatChaser, FleeScore);
	}

	// 4. 와리가리 방지 (현재 행동에 관성 보너스, 단 긴급 도망은 예외)
	const ETailBotAction PrevAction = static_cast<ETailBotAction>(BB->GetValueAsEnum(CurrentActionKey.SelectedKeyName));
	if (FleeScore < 0.85f)
	{
		switch (PrevAction)
		{
		case ETailBotAction::Flee:    FleeScore += HysteresisBonus; break;
		case ETailBotAction::Chase:   ChaseScore += HysteresisBonus; break;
		case ETailBotAction::Vending: VendingScore += HysteresisBonus; break;
		case ETailBotAction::Roam:    RoamScore += HysteresisBonus; break;
		default: break;
		}
	}

	// 5. 최고 점수 행동 선택
	ETailBotAction BestAction = ETailBotAction::Roam;
	float BestScore = RoamScore;

	auto PickIfBetter = [&](ETailBotAction Action, float Score)
	{
		if (Score > BestScore)
		{
			BestScore = Score;
			BestAction = Action;
		}
	};

	PickIfBetter(ETailBotAction::Vending, VendingScore);
	PickIfBetter(ETailBotAction::Chase, ChaseScore);
	PickIfBetter(ETailBotAction::Flee, FleeScore);

	// 6. 블랙보드 갱신
	BB->SetValueAsEnum(CurrentActionKey.SelectedKeyName, static_cast<uint8>(BestAction));
	BB->SetValueAsObject(TargetActorKey.SelectedKeyName, PerceivedTarget);
	BB->SetValueAsObject(ChaserActorKey.SelectedKeyName, ThreatChaser);
	BB->SetValueAsObject(VendingMachineKey.SelectedKeyName, BestVending);

	// 7. 튜닝용 머리 위 디버그 텍스트
	if (bShowDebugScore)
	{
		const FString DebugText = FString::Printf(
			TEXT("[%s]\nF:%.2f C:%.2f V:%.2f R:%.2f"),
			*StaticEnum<ETailBotAction>()->GetNameStringByValue(static_cast<int64>(BestAction)),
			FleeScore, ChaseScore, VendingScore, RoamScore
		);
		DrawDebugString(GetWorld(), SelfPawn->GetActorLocation() + FVector(0, 0, 120.f), DebugText, nullptr, FColor::Yellow, Interval, true);
	}
}

float UBTService_EvaluateActions::CalcFleeScore(const APawn* SelfPawn, const AActor* Chaser, float RemainingTime) const
{
	if (!Chaser) return 0.f;

	const float Dist = FVector::Dist(SelfPawn->GetActorLocation(), Chaser->GetActorLocation());
	if (Dist > DangerRange) return 0.f;

	// 가까울수록 0.75 ~ 1.0
	const float Proximity = 1.f - FMath::Clamp(Dist / DangerRange, 0.f, 1.f);
	float Score = FMath::Lerp(0.75f, 1.0f, Proximity);

	// 시간 간당간당하면 도망 포기하고 목표 잡으러 감
	if (RemainingTime <= DesperateTimeThreshold)
	{
		Score *= 0.5f;
	}
	return Score;
}

float UBTService_EvaluateActions::CalcChaseScore(const APawn* SelfPawn, const AActor* Target) const
{
	if (!Target) return 0.f;

	const float Dist = FVector::Dist(SelfPawn->GetActorLocation(), Target->GetActorLocation());
	if (Dist > SightRange) return 0.f;

	// 보이면 기본 0.55, 가까울수록 0.90
	const float Proximity = 1.f - FMath::Clamp(Dist / SightRange, 0.f, 1.f);
	return FMath::Lerp(0.55f, 0.90f, Proximity);
}

float UBTService_EvaluateActions::CalcVendingScore(const APawn* SelfPawn, const AActor* Vending, float RemainingTime, float FleeScore, bool bHasItem) const
{
	// 아이템 있거나, 자판기 없거나, 시간 마진 부족하면 컷
	if (bHasItem || !Vending || RemainingTime <= MinTimeForVending) return 0.f;

	// 추격자 가까운데 캐스팅하면 자살행위
	if (FleeScore > 0.5f) return 0.f;

	// 시간 여유 점수 (0.0 ~ 0.5)
	const float TimeFactor = FMath::Clamp((RemainingTime - MinTimeForVending) / 60.f, 0.f, 1.f) * 0.5f;

	// 자판기 거리 보정 (가까울수록 최대 +0.25)
	const float Dist = FVector::Dist(SelfPawn->GetActorLocation(), Vending->GetActorLocation());
	const float DistFactor = (1.f - FMath::Clamp(Dist / SightRange, 0.f, 1.f)) * 0.25f;

	return TimeFactor + DistFactor;
}

void UBTService_EvaluateActions::TryUseHeldItem(APawn* SelfPawn, AActor* Target, AActor* Chaser, float FleeScore) const
{
	// TODO: 아이템 타입별 사용 분기
	// 1. 즉시 사용형 (초콜릿, 리버스, ?카드, 와다닥) -> 바로 TryUseItem
	// 2. 방어/도주형 (유체화, 투명화, 텔레포트, 반격) -> FleeScore > 0.75f일 때
	// 3. 공격/추격형 (바나나, 그래플링 훅) -> Target != nullptr && 거리/시야 조건 맞을 때
}