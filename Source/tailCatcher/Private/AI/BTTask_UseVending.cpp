#include "AI/BTTask_UseVending.h"
#include "AIController.h"
#include "Character/TailCharacter.h"
#include "World/VendingMachine.h"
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

	ATailCharacter* TailChar = Cast<ATailCharacter>(SelfPawn);
	AVendingMachine* Machine = Cast<AVendingMachine>(VendingActor);
	if (!TailChar || !TailChar->TryStartVending(Machine)) return EBTNodeResult::Failed;
	return EBTNodeResult::InProgress;
}

void UBTTask_UseVending::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AAIController* AI = OwnerComp.GetAIOwner();
	const ATailCharacter* Character = AI ? Cast<ATailCharacter>(AI->GetPawn()) : nullptr;
	if (Character && Character->IsVending()) return;
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	const AVendingMachine* Machine = BB ? Cast<AVendingMachine>(BB->GetValueAsObject(GetSelectedBlackboardKey())) : nullptr;
	FinishLatentTask(OwnerComp, Machine && Machine->GetRefillProgress() < 1.f ? EBTNodeResult::Succeeded : EBTNodeResult::Failed);
}

EBTNodeResult::Type UBTTask_UseVending::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 도망(Flee) 등으로 자판기 캐스팅 도중 끊겼을 때 호출됨
	if (AAIController* AI = OwnerComp.GetAIOwner())
	{
		if (ATailCharacter* Character = Cast<ATailCharacter>(AI->GetPawn())) Character->CancelVending();
	}
	return Super::AbortTask(OwnerComp, NodeMemory);
}
