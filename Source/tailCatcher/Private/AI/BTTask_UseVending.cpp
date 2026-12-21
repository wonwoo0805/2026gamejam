#include "AI/BTTask_UseVending.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTTask_UseVending::UBTTask_UseVending()
{
	NodeName = TEXT("Use Vending");
	bNotifyTick = true;

	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_UseVending, BlackboardKey), AActor::StaticClass());
}

EBTNodeResult::Type UBTTask_UseVending::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AICon = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* SelfPawn = AICon ? AICon->GetPawn() : nullptr;
	if (!SelfPawn || !BB) return EBTNodeResult::Failed;

	AActor* VendingActor = Cast<AActor>(BB->GetValueAsObject(GetSelectedBlackboardKey()));
	if (!VendingActor) return EBTNodeResult::Failed;

	if (FVector::Dist2D(SelfPawn->GetActorLocation(), VendingActor->GetActorLocation()) > InteractRange)
	{
		return EBTNodeResult::Failed;
	}

	// TODO: 친구 코드 연동 후 아래 주석 해제
	// ATailCharacter* TailChar = Cast<ATailCharacter>(SelfPawn);
	// AVendingMachine* Machine = Cast<AVendingMachine>(VendingActor);
	// if (!TailChar || !Machine || !TailChar->TryUseVending(Machine))
	// {
	//     return EBTNodeResult::Failed;
	// }

	FUseVendingMemory* Mem = CastInstanceNodeMemory<FUseVendingMemory>(NodeMemory);
	Mem->ElapsedTime = 0.f;

	return EBTNodeResult::InProgress;
}

void UBTTask_UseVending::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	FUseVendingMemory* Mem = CastInstanceNodeMemory<FUseVendingMemory>(NodeMemory);
	Mem->ElapsedTime += DeltaSeconds;

	// TODO: 친구 코드 연동 후에는 캐스팅이 끝났는지로 완료 판정
	// if (const ATailCharacter* TailChar = Cast<ATailCharacter>(OwnerComp.GetAIOwner()->GetPawn()))
	// {
	//     if (!TailChar->IsCasting())
	//     {
	//         FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	//         return;
	//     }
	// }

	// 연동 전 테스트용 & 무한 대기 방지 타임아웃
	if (Mem->ElapsedTime >= CastWaitDuration)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

EBTNodeResult::Type UBTTask_UseVending::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 도망(Flee) 등으로 자판기 캐스팅 도중 끊겼을 때 호출됨
	// TODO: 캐릭터에 수동 캐스팅 취소 함수가 따로 있으면 여기서 호출 (TailChar->CancelCasting())
	return Super::AbortTask(OwnerComp, NodeMemory);
}