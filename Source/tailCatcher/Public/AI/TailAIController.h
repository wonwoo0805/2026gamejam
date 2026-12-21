// TailAIController.h - 봇. 같은 ATailCharacter를 조종하고 Try* 함수를 직접 호출한다.
#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "TailAIController.generated.h"

class ATailCharacter;
class ATailPlayerState;
class AVendingMachine;

UCLASS()
class TAILCATCHER_API ATailAIController : public AAIController
{
	GENERATED_BODY()

public:
	/** 생성자에서 반드시 bWantsPlayerState = true (없으면 꼬리 순서에 못 들어감) */
	ATailAIController();

	// ===== StateTree/BT 태스크가 쓰는 질의 =====
	UFUNCTION(BlueprintPure, Category = "Tail|AI") ATailCharacter* GetTailCharacter() const;
	UFUNCTION(BlueprintPure, Category = "Tail|AI") ATailPlayerState* GetMyTarget() const;
	/** GameMode::GetChaserOf 래핑 */
	UFUNCTION(BlueprintPure, Category = "Tail|AI") ATailPlayerState* GetMyChaser() const;
	/** 추격자가 DangerRadius 안에 있고 시야에 보이면 true (난이도 조절 지점) */
	UFUNCTION(BlueprintPure, Category = "Tail|AI") bool IsChaserNear() const;
	UFUNCTION(BlueprintPure, Category = "Tail|AI") AVendingMachine* FindNearestReadyVending() const;

	// ===== 행동 래퍼 (일부러 오차와 반응 지연을 넣는 곳) =====
	UFUNCTION(BlueprintCallable, Category = "Tail|AI") bool BotAttackTarget();
	UFUNCTION(BlueprintCallable, Category = "Tail|AI") bool BotUseItem(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "Tail|AI") bool BotStartVending(AVendingMachine* Machine);
	UFUNCTION(BlueprintCallable, Category = "Tail|AI") void BotCancelVending();

	ATailCharacter* FindVisibleTarget(float Range) const;
	ATailCharacter* FindThreat(float Range) const;
	bool UseItemOn(int32 Slot, AActor* Target);

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") TObjectPtr<class UBehaviorTree> BehaviorTree;
	virtual void OnPossess(APawn* InPawn) override;

	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") float DangerRadius = 800.f;
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") float ReactionDelay = 0.4f;
	/** 조준 오차 (도). 커질수록 헛스윙과 오타격 증가 */
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") float AimErrorDegrees = 8.f;
};
