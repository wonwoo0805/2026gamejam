#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "BTTask_UseVending.generated.h"

struct FUseVendingMemory
{
	float ElapsedTime = 0.f;
};

UCLASS()
class TAILCATCHER_API UBTTask_UseVending : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UBTTask_UseVending();

protected:
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(FUseVendingMemory); }
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	UPROPERTY(EditAnywhere, Category = "AI|Vending")
	float InteractRange = 220.f;

	// 캐릭터 IsCasting() 연동 전 임시 대기 시간 & 안전 타임아웃
	UPROPERTY(EditAnywhere, Category = "AI|Vending")
	float CastWaitDuration = 1.1f;
};