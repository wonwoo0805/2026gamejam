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
	Interval = 0.1f;
	RandomDeviation = 0.02f;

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

	float FleeScore    = CalcFleeScore(SelfPawn, ThreatChaser, RemainingTime);
	float ChaseScore   = CalcChaseScore(SelfPawn, PerceivedTarget);
	float VendingScore = CalcVendingScore(SelfPawn, BestVending, RemainingTime, FleeScore, !PS->HasEmptySlot());
	if (ThreatChaser && Character->GetStatus()->HasStatus(ETailStatus::HitBoost)) FleeScore = 2.f;
	float RoamScore    = 0.2f;

	if (bHasItem)
	{
		TryUseHeldItem(SelfPawn, PerceivedTarget, ThreatChaser, FleeScore);
	}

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

	BB->SetValueAsEnum(CurrentActionKey.SelectedKeyName, static_cast<uint8>(BestAction));
	BB->SetValueAsObject(TargetActorKey.SelectedKeyName, PerceivedTarget);
	BB->SetValueAsObject(ChaserActorKey.SelectedKeyName, ThreatChaser);
	BB->SetValueAsObject(VendingMachineKey.SelectedKeyName, BestVending);

	// 추격 중 사거리 안에 들어오면 멈추지 않고 달리면서 바로 공격
	if (BestAction == ETailBotAction::Chase && PerceivedTarget)
	{
		Bot->TryAttackIfInRange(PerceivedTarget);
	}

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

	const float Proximity = 1.f - FMath::Clamp(Dist / DangerRange, 0.f, 1.f);
	float Score = FMath::Lerp(0.75f, 1.0f, Proximity);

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

	const float Proximity = 1.f - FMath::Clamp(Dist / SightRange, 0.f, 1.f);
	return FMath::Lerp(0.55f, 0.90f, Proximity);
}

float UBTService_EvaluateActions::CalcVendingScore(const APawn* SelfPawn, const AActor* Vending, float RemainingTime, float FleeScore, bool bInventoryFull) const
{
	if (bInventoryFull || !Vending || RemainingTime <= MinTimeForVending) return 0.f;
	if (FleeScore > 0.5f) return 0.f;

	const float Dist = FVector::Dist(SelfPawn->GetActorLocation(), Vending->GetActorLocation());
	if (Dist > SightRange * 0.7f) return 0.f; // 근처에 자판기 보일 때만 뽑기 고려

	const float TimeFactor = FMath::Clamp((RemainingTime - MinTimeForVending) / 60.f, 0.f, 1.f) * 0.45f;
	const float DistFactor = (1.f - FMath::Clamp(Dist / (SightRange * 0.7f), 0.f, 1.f)) * 0.25f;

	return TimeFactor + DistFactor;
}

void UBTService_EvaluateActions::TryUseHeldItem(APawn* SelfPawn, AActor* Target, AActor* Chaser, float FleeScore) const
{
	ATailAIController* Bot = Cast<ATailAIController>(SelfPawn->GetController());
	const ATailPlayerState* PS = Bot ? Bot->GetPlayerState<ATailPlayerState>() : nullptr;
	if (!Bot || !PS) return;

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
			if (!Chaser || FleeScore < 0.75f) continue;
			break;
		case ETailItem::RevealTarget:
			// 목표가 안 보일 때 써서 위치 파악 + 슬롯 비우기
			if (Target) continue;
			break;
		default:
			break;
		}

		if (Bot->UseItemOn(Slot, Target)) break;
	}
}