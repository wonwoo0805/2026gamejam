#include "AI/BTTask_TailAttack.h"
#include "AIController.h"
#include "Character/TailCharacter.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTTask_TailAttack::UBTTask_TailAttack()
{
	NodeName = TEXT("Tail Attack");
	bNotifyTick = true;

	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_TailAttack, BlackboardKey), AActor::StaticClass());
}

EBTNodeResult::Type UBTTask_TailAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AICon = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* SelfPawn = AICon ? AICon->GetPawn() : nullptr;
	if (!SelfPawn || !BB) return EBTNodeResult::Failed;

	const AActor* Target = Cast<AActor>(BB->GetValueAsObject(GetSelectedBlackboardKey()));
	if (!Target) return EBTNodeResult::Failed;

	FTailAttackMemory* Mem = CastInstanceNodeMemory<FTailAttackMemory>(NodeMemory);
	Mem->ElapsedTime = 0.f;
	Mem->ReactionDelay = FMath::RandRange(MinReactionDelay, MaxReactionDelay);

	return EBTNodeResult::InProgress;
}

void UBTTask_TailAttack::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	FTailAttackMemory* Mem = CastInstanceNodeMemory<FTailAttackMemory>(NodeMemory);
	Mem->ElapsedTime += DeltaSeconds;

	if (Mem->ElapsedTime < Mem->ReactionDelay)
	{
		return;
	}

	AAIController* AICon = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* SelfPawn = AICon ? AICon->GetPawn() : nullptr;
	const AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(GetSelectedBlackboardKey())) : nullptr;

	if (!SelfPawn || !Target)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	// 뜸 들이는 사이 상대가 멀어졌으면 실패 처리하고 다시 추격
	if (FVector::Dist2D(SelfPawn->GetActorLocation(), Target->GetActorLocation()) > MaxAttackRange)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	FVector AimDir = Target->GetActorLocation() - SelfPawn->GetActorLocation();
	AimDir.Z = 0.f;
	if (!AimDir.Normalize())
	{
		AimDir = SelfPawn->GetActorForwardVector();
	}

	// 약간의 조준 오차 추가
	const float YawOffset = FMath::RandRange(-AimErrorDegrees, AimErrorDegrees);
	AimDir = AimDir.RotateAngleAxis(YawOffset, FVector::UpVector);

	SelfPawn->SetActorRotation(AimDir.Rotation());

	ATailCharacter* TailChar = Cast<ATailCharacter>(SelfPawn);
	FinishLatentTask(OwnerComp, TailChar && TailChar->TryAttack(AimDir) ? EBTNodeResult::Succeeded : EBTNodeResult::Failed);
}
