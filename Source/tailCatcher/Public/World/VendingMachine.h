// VendingMachine.h - F로 10초 채널링해서 아이템 1개. 사용 후 30초 리필
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VendingMachine.generated.h"

class ATailCharacter;
class UItemDefinition;
class UStaticMeshComponent;
class USphereComponent;

UCLASS()
class TAILCATCHER_API AVendingMachine : public AActor
{
	GENERATED_BODY()

public:
	AVendingMachine();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 리필 완료 + 아무도 쓰지 않는 중 */
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsReady() const;
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsInUse() const { return CurrentUser != nullptr; }
	/** 리필 진행도 0~1 (자판기 위 게이지용) */
	UFUNCTION(BlueprintPure, Category = "Tail") float GetRefillProgress() const;

	// ===== 서버 전용 (Character가 호출) =====
	bool AuthBeginUse(ATailCharacter* User);
	void AuthCancelUse(ATailCharacter* User);
	/** 채널링 완료. 뽑은 아이템을 반환하고 리필 시작 */
	UItemDefinition* AuthCompleteUse(ATailCharacter* User);

protected:
	/** Config의 ItemPool에서 가중치 랜덤 */
	UItemDefinition* RollItem() const;

	UFUNCTION(BlueprintImplementableEvent) void OnUsageChanged(bool bInUse);
	UFUNCTION(BlueprintImplementableEvent) void OnDispensed();
	UFUNCTION() void OnRep_CurrentUser();     // 뽑는 중 불빛/소리 켜기
	UFUNCTION(NetMulticast, Unreliable) void Multicast_PlayDispense();

	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentUser) TObjectPtr<ATailCharacter> CurrentUser;
	UPROPERTY(Replicated) float RefillDuration = 30.f;
	UPROPERTY(Replicated) double RefillEndServerTime = 0.0;
};
