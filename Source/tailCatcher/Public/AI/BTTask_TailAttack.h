#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "BTTask_TailAttack.generated.h"

struct FTailAttackMemory
{
	float ElapsedTime = 0.f;
	float ReactionDelay = 0.f;
};

UCLASS()
class TAILCATCHER_API UBTTask_TailAttack : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UBTTask_TailAttack();

protected:
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(FTailAttackMemory); }
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "AI|Attack")
	float MaxAttackRange = 220.f;

	UPROPERTY(EditAnywhere, Category = "AI|Attack")
	float MinReactionDelay = 0.15f;

	UPROPERTY(EditAnywhere, Category = "AI|Attack")
	float MaxReactionDelay = 0.30f;

	// 좌우 최대 조준 오차(도). 가끔 헛스윙하게 만드는 값
	UPROPERTY(EditAnywhere, Category = "AI|Attack")
	float AimErrorDegrees = 18.f;
};