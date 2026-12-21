#include "AI/BTService_EvaluateActions.h"
#include "AI/TailAIController.h"
#include "Character/TailCharacter.h"
#include "Character/TailStatusComponent.h"
#include "Player/TailPlayerState.h"
#include "Items/ItemDefinition.h"
#include "World/VendingMachine.h"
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

	ATailAIController* Bot = Cast<ATailAIController>(AICon);
	ATailCharacter* Character = Bot ? Bot->GetTailCharacter() : nullptr;
	ATailPlayerState* PS = Character ? Character->GetTailPlayerState() : nullptr;
	if (!PS || (!Character->CanAct() && !Character->IsVending()))
	{
		BB->SetValueAsEnum(CurrentActionKey.SelectedKeyName, uint8(ETailBotAction::None));
		return;
	}

	// 1. 실제 인벤토리와 시야를 기준으로 판단한다. 위장 색에 속을 수 있다.
	const float RemainingTime = PS->GetRemainingTime();
	const bool bHasItem = PS->GetItemInSlot(0) || PS->GetItemInSlot(1);
	AActor* PerceivedTarget = Bot->FindVisibleTarget(SightRange);
	AActor* ThreatChaser = Bot->FindThreat(DangerRange);
	if (Character->IsVending())
	{
		if (!ThreatChaser) return;
		Bot->BotCancelVending();
	}
	AActor* BestVending = PS->HasEmptySlot() ? Bot->FindNearestReadyVending() : nullptr;

	// 2. 행동별 점수 계산
	float FleeScore    = CalcFleeScore(SelfPawn, ThreatChaser, RemainingTime);
	float ChaseScore   = CalcChaseScore(SelfPawn, PerceivedTarget);
	float VendingScore = CalcVendingScore(SelfPawn, BestVending, RemainingTime, FleeScore, !PS->HasEmptySlot());
	if (ThreatChaser && Character->GetStatus()->HasStatus(ETailStatus::HitBoost)) FleeScore = 2.f;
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

float UBTService_EvaluateActions::CalcVendingScore(const APawn* SelfPawn, const AActor* Vending, float RemainingTime, float FleeScore, bool bInventoryFull) const
{
	// 빈 슬롯이 없거나, 자판기 없거나, 시간 마진 부족하면 컷
	if (bInventoryFull || !Vending || RemainingTime <= MinTimeForVending) return 0.f;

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
	ATailAIController* Bot = Cast<ATailAIController>(SelfPawn->GetController());
	if (!Bot) return;
	const ATailPlayerState* PS = Bot->GetPlayerState<ATailPlayerState>();
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		const UItemDefinition* Item = PS->GetItemInSlot(Slot);
		if (!Item) continue;
		if (Item->Targeting != EItemTargeting::Self && (!Target || SelfPawn->GetDistanceTo(Target) > Item->Range)) continue;
		switch (Item->Kind)
		{
		case ETailItem::Fluid:
		case ETailItem::Invisible:
		case ETailItem::Counter:
		case ETailItem::Disguise:
		case ETailItem::Teleport:
			if (!Chaser && FleeScore < 0.75f) continue;
			break;
		case ETailItem::RevealTarget: continue;
		default: break;
		}
		if (Bot->UseItemOn(Slot, Target)) break;
	}
}
