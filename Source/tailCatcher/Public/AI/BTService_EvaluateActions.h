#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTService_EvaluateActions.generated.h"


UCLASS()
class TAILCATCHER_API UBTService_EvaluateActions : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_EvaluateActions();

protected:
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	// 블랙보드 키 바인딩
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector CurrentActionKey;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector ChaserActorKey;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector VendingMachineKey;

	// 튜닝 파라미터 (에디터 BT 노드 디테일에서 바로 조절)
	UPROPERTY(EditAnywhere, Category = "AI|Tuning")
	float SightRange = 1800.f;

	UPROPERTY(EditAnywhere, Category = "AI|Tuning")
	float DangerRange = 750.f;

	UPROPERTY(EditAnywhere, Category = "AI|Tuning")
	float MinTimeForVending = 25.f;

	UPROPERTY(EditAnywhere, Category = "AI|Tuning")
	float DesperateTimeThreshold = 15.f;

	UPROPERTY(EditAnywhere, Category = "AI|Tuning")
	float HysteresisBonus = 0.15f;

	UPROPERTY(EditAnywhere, Category = "AI|Debug")
	bool bShowDebugScore = false;

private:
	// 점수 계산 헬퍼
	float CalcFleeScore(const APawn* SelfPawn, const AActor* Chaser, float RemainingTime) const;
	float CalcChaseScore(const APawn* SelfPawn, const AActor* Target) const;
	float CalcVendingScore(const APawn* SelfPawn, const AActor* Vending, float RemainingTime, float FleeScore, bool bInventoryFull) const;

	// 아이템 사용 체크 (이동 상태와 별개로 실행)
	void TryUseHeldItem(APawn* SelfPawn, AActor* Target, AActor* Chaser, float FleeScore) const;
};
