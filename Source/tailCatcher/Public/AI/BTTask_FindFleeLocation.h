#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "BTTask_FindFleeLocation.generated.h"

UCLASS()
class TAILCATCHER_API UBTTask_FindFleeLocation : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UBTTask_FindFleeLocation();

protected:
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector ChaserActorKey;

	UPROPERTY(EditAnywhere, Category = "AI|Flee")
	float FleeDistance = 450.f;

	UPROPERTY(EditAnywhere, Category = "AI|Flee")
	float SearchRadius = 200.f;
};