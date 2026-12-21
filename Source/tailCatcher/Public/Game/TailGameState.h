// TailGameState.h - 모두에게 복제되는 경기 정보와 전체 알림
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Core/TailTypes.h"
#include "TailGameState.generated.h"
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTailChainOrderChanged);

class ATailPlayerState;
class UItemDefinition;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnTailCatch, ATailPlayerState*, Attacker, ATailPlayerState*, Victim, float, Amount, bool, bCorrectTarget);

UCLASS()
class TAILCATCHER_API ATailGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ATailGameState();
	UPROPERTY() TArray<TObjectPtr<UItemDefinition>> DefaultItems;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Tail") ETailMatchPhase GetMatchPhase() const { return MatchPhase; }
	/** 카운트다운 남은 시간 (UI용) */
	UFUNCTION(BlueprintPure, Category = "Tail") float GetPhaseTimeRemaining() const;

	/** 서버: GameMode만 호출 */
	void AuthSetMatchPhase(ETailMatchPhase NewPhase, float PhaseDuration = 0.f);

	// ===== 전체 알림 =====
	/** 잡기 결과 (숫자 팝업, 킬로그). bCorrectTarget=false면 패널티 */
	UFUNCTION(NetMulticast, Unreliable) void Multicast_OnCatch(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget);
	UFUNCTION(NetMulticast, Reliable) void Multicast_OnEliminated(ATailPlayerState* Eliminated);
	/** 리버스, 셔플 등으로 모두의 목표가 바뀜 */
	UFUNCTION(NetMulticast, Reliable) void Multicast_OnChainChanged(FName Cause);
	UFUNCTION(NetMulticast, Reliable) void Multicast_OnMatchEnded(ATailPlayerState* Winner);

	UPROPERTY(BlueprintAssignable) FOnTailMatchPhaseChanged OnMatchPhaseChanged;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Tail") TArray<int32> Rankings;

	/** UI용 꼬리 순서. 탈락자도 자리에 남음 */
	UPROPERTY(ReplicatedUsing = OnRep_ChainOrder, BlueprintReadOnly, Category = "Tail") TArray<TObjectPtr<ATailPlayerState>> ChainOrder;
	UPROPERTY(BlueprintAssignable) FOnTailChainOrderChanged OnChainOrderChanged;
	void AuthSetChainOrder(const TArray<TObjectPtr<ATailPlayerState>>& NewOrder);

	UPROPERTY(BlueprintAssignable) FOnTailCatch OnCatchEvent;

protected:
	UFUNCTION(BlueprintImplementableEvent) void OnCatch(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget);
	UFUNCTION(BlueprintImplementableEvent) void OnEliminated(ATailPlayerState* Eliminated);
	UFUNCTION(BlueprintImplementableEvent) void OnChainChanged(FName Cause);
	UFUNCTION(BlueprintImplementableEvent) void OnMatchEnded(ATailPlayerState* Winner);
	UFUNCTION() void OnRep_MatchPhase();

	UPROPERTY(ReplicatedUsing = OnRep_MatchPhase) ETailMatchPhase MatchPhase = ETailMatchPhase::Lobby;
	UPROPERTY(Replicated) double PhaseEndServerTime = 0.0;

	UFUNCTION() void OnRep_ChainOrder();
};
