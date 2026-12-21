// TailPlayerState.h - 경기 내내 유지되는 플레이어 정보 (시간, 색깔, 목표, 아이템)
// 규칙: "Auth" 접두사 함수는 서버에서 GameMode/아이템 효과만 호출한다 (RPC 아님).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Core/TailTypes.h"
#include "TailPlayerState.generated.h"

class UItemDefinition;

UCLASS()
class TAILCATCHER_API ATailPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ATailPlayerState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ===== 조회 (어디서나) =====
	/** TimeSync와 서버 시각으로 계산한 현재 남은 시간 */
	UFUNCTION(BlueprintPure, Category = "Tail") float GetRemainingTime() const;
	/** 클라이언트에서는 본인 것만 유효 (OwnerOnly 복제) */
	UFUNCTION(BlueprintPure, Category = "Tail") ATailPlayerState* GetTargetPlayerState() const { return Target; }
	UFUNCTION(BlueprintPure, Category = "Tail") UItemDefinition* GetItemInSlot(int32 SlotIndex) const;
	UFUNCTION(BlueprintPure, Category = "Tail") bool HasEmptySlot() const;
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsAlive() const { return bAlive; }
	UFUNCTION(BlueprintPure, Category = "Tail") int32 GetTailNumber() const { return TailNumber; }
	/** 화면에 보이는 색 (위장 중이면 가짜 색) */
	UFUNCTION(BlueprintPure, Category = "Tail") FLinearColor GetDisplayColor() const;
	/** 판정용 진짜 색 */
	UFUNCTION(BlueprintPure, Category = "Tail") FLinearColor GetTrueColor() const { return TrueColor; }

	// ===== 서버 전용 =====
	void AuthResetInventory(int32 Slots);
	void AuthInitIdentity(int32 InNumber, const FLinearColor& InColor);
	/** GameMode에서만 호출. 값을 다시 찍어 복제 */
	void AuthSetRemainingTime(float NewRemaining, bool bRunning);
	void AuthSetTarget(ATailPlayerState* NewTarget);
	void AuthSetAlive(bool bNewAlive);
	void AuthSetFakeColor(const FLinearColor& InFakeColor);
	void AuthClearFakeColor();
	void AuthDisguise(const FLinearColor& Color, float Duration);
	/** 빈 칸에 넣음. 빈 칸이 없으면 false */
	bool AuthAddItem(UItemDefinition* Item);
	void AuthRemoveItem(int32 SlotIndex);

	// ===== UI 델리게이트 =====
	UPROPERTY(BlueprintAssignable) FOnTailTimeChanged OnTimeChanged;
	UPROPERTY(BlueprintAssignable) FOnTailTargetChanged OnTargetChanged;
	UPROPERTY(BlueprintAssignable) FOnTailItemsChanged OnItemsChanged;
	UPROPERTY(BlueprintAssignable) FOnTailAliveChanged OnAliveChanged;
	UPROPERTY(BlueprintAssignable) FOnTailColorChanged OnColorChanged;

protected:
	FTimerHandle DisguiseTimer;
	bool bWasDisguised = false;
	// 리슨 서버 호스트에서는 OnRep이 자동 호출되지 않으므로 Auth 함수에서 직접 호출한다.
	UFUNCTION() void OnRep_TimeSync();
	UFUNCTION() void OnRep_Target();
	UFUNCTION() void OnRep_Items();
	UFUNCTION() void OnRep_Alive();
	UFUNCTION() void OnRep_Color();

	UPROPERTY(ReplicatedUsing = OnRep_TimeSync) FTailTimeSync TimeSync;
	UPROPERTY(Replicated) int32 TailNumber = INDEX_NONE;
	UPROPERTY(ReplicatedUsing = OnRep_Color) FLinearColor TrueColor = FLinearColor::White;
	UPROPERTY(ReplicatedUsing = OnRep_Color) FLinearColor FakeColor = FLinearColor::White;
	UPROPERTY(ReplicatedUsing = OnRep_Color) bool bHasFakeColor = false;
	UPROPERTY(ReplicatedUsing = OnRep_Alive) bool bAlive = true;

	/** COND_OwnerOnly */
	UPROPERTY(ReplicatedUsing = OnRep_Target) TObjectPtr<ATailPlayerState> Target;
	/** COND_OwnerOnly. 크기 = Config->InventorySlots, 빈 칸은 nullptr */
	UPROPERTY(ReplicatedUsing = OnRep_Items) TArray<TObjectPtr<UItemDefinition>> Items;
};
