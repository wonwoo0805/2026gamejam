#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "BTTask_FindFleeLocation.generated.h"

struct FFleeTaskMemory
{
	float ReevalTimer = 0.f;
	float StuckTimer = 0.f;
	FVector LastPos = FVector::ZeroVector;
};

UCLASS()
class TAILCATCHER_API UBTTask_FindFleeLocation : public UBTTask_BlackboardBase
{
	GENERATED_BODY()

public:
	UBTTask_FindFleeLocation();

protected:
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(FFleeTaskMemory); }
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	bool FindBestFleePoint(AAIController* AICon, const APawn* SelfPawn, const AActor* Chaser, FVector& OutLoc) const;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector ChaserActorKey;

	UPROPERTY(EditAnywhere, Category = "AI|Flee")
	float FleeDistance = 500.f;

	UPROPERTY(EditAnywhere, Category = "AI|Flee")
	float SearchRadius = 150.f;

	UPROPERTY(EditAnywhere, Category = "AI|Flee")
	float ReevalInterval = 0.35f;
};