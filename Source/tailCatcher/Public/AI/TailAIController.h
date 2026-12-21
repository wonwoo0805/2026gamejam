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
	ATailAIController();

	UFUNCTION(BlueprintPure, Category = "Tail|AI") ATailCharacter* GetTailCharacter() const;
	UFUNCTION(BlueprintPure, Category = "Tail|AI") ATailPlayerState* GetMyTarget() const;
	UFUNCTION(BlueprintPure, Category = "Tail|AI") ATailPlayerState* GetMyChaser() const;
	UFUNCTION(BlueprintPure, Category = "Tail|AI") AVendingMachine* FindNearestReadyVending() const;

	UFUNCTION(BlueprintCallable, Category = "Tail|AI") bool BotStartVending(AVendingMachine* Machine);
	UFUNCTION(BlueprintCallable, Category = "Tail|AI") void BotCancelVending();

	ATailCharacter* FindVisibleTarget(float Range) const;
	ATailCharacter* FindThreat(float Range) const;
	bool TryAttackIfInRange(AActor* Target);
	bool UseItemOn(int32 Slot, AActor* Target);
	void NotifyWrongTarget(const AActor* WrongActor);
protected:
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") TObjectPtr<class UBehaviorTree> BehaviorTree;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	// 이 거리 안에 추격자가 들어오면 이동 방향 무시하고 무조건 위협 처리
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") float CloseThreatRange = 350.f;
	// 시야에서 놓쳐도 기억을 유지하는 시간 (초)
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") float TargetMemoryDuration = 2.5f;
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") float ThreatMemoryDuration = 1.5f;
	// 공격 조준 오차 (도)
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") float AimErrorDegrees = 12.f;
	UPROPERTY(EditDefaultsOnly, Category = "Tail|AI") float WrongTargetIgnoreDuration = 6.f;
private:
	mutable TWeakObjectPtr<ATailCharacter> CachedTarget;
	mutable double CachedTargetTime = -100.0;

	mutable TWeakObjectPtr<ATailCharacter> CachedChaser;
	mutable double CachedChaserTime = -100.0;

	mutable TWeakObjectPtr<const ATailPlayerState> LastTargetPS;
	mutable TMap<TWeakObjectPtr<const AActor>, double> IgnoredTargets;
};