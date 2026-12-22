// TailGameMode.h - 서버에만 존재. 스폰, 꼬리 순서, 모든 판정, 승패
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/TailTypes.h"
#include "TailGameMode.generated.h"

class UTailGameConfig;
class ATailPlayerState;
class ATailCharacter;
class ATailAIController;

UCLASS()
class TAILCATCHER_API ATailGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATailGameMode(); // DefaultPawn/PC/PS/GameState 클래스 지정

	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	/** 경기 맵에서 방장이 시작을 요청하면 호출 */
	UFUNCTION(BlueprintCallable, Category = "Tail") void StartTailMatch();
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsMatchInProgress() const;

	// ===== 판정 =====
	/** 근접 타격과 바나나 명중이 모두 여기로 온다 */
	void ResolveCatch(ATailCharacter* Attacker, ATailCharacter* Victim);
	/** 실제로 바뀐 양을 반환. 0초가 되면 다음 탈락 검사에서 처리 */
	float ModifyTime(ATailPlayerState* PS, float Delta, ETimeChangeReason Reason, AActor* InInstigator = nullptr);
	/** From에서 To로 min(Amount, From 남은 시간)만큼 이동. 실제 이동량 반환 */
	float TransferTime(ATailPlayerState* From, ATailPlayerState* To, float Amount, ETimeChangeReason Reason = ETimeChangeReason::Steal);
	/** 와쵸키 사용 시 전원에게서 시간을 걷은 뒤 참가자 한 명에게 전액 지급 */
	void ApplyWatchoki(ATailCharacter* User);

	// ===== 꼬리 순서 =====
	/** 나를 쫓는 사람 (봇 도망 판단용) */
	ATailPlayerState* GetChaserOf(const ATailPlayerState* PS) const;
	TArray<ATailPlayerState*> GetAlivePlayers() const;
	void ReverseChain();  // 우노 리버스
	void ShuffleChain();  // ? 카드

	// ===== 유틸 =====
	const UTailGameConfig* GetConfig() const { return Config; }
	/** 반격 함정의 강제 이동과 봇 스폰에 사용 */
	FTransform FindRandomSpawnTransform() const;

protected:
	/** 서버에서 카운트다운이 끝난 뒤 맵별 이벤트를 시작한다. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Tail|Match")
	void OnTailMatchStarted();

	/** 결과 화면으로 전환할 때 맵별 타이머를 정리한다. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Tail|Match")
	void OnTailMatchEnded();

	void AssignIdentity(ATailPlayerState* PS);   // 번호와 색 부여
	bool SpawnLobbyBots(int32 Count);
	ATailAIController* SpawnBot();
	void InitPlayersForMatch();                   // 시간, 스탯 초기화

	void BuildChain();
	void RemoveFromChain(ATailPlayerState* PS);
	/** Chain을 기준으로 모든 PS의 Target 재설정 */
	void RefreshTargets();

	void BeginCountdown();
	void BeginPlaying();
	/** 0.1초마다 남은 시간 0 이하인 생존자 탈락 처리 */
	void CheckEliminations();
	void EliminatePlayer(ATailPlayerState* PS);
	/** 생존자 1명이면 종료 */
	void CheckWinCondition();
	void EndTailMatch(ATailPlayerState* Winner);

	UPROPERTY(EditDefaultsOnly, Category = "Tail") TObjectPtr<UTailGameConfig> Config;
	UPROPERTY(EditDefaultsOnly, Category = "Tail") TSubclassOf<ATailAIController> BotControllerClass;
	UPROPERTY(EditDefaultsOnly, Category = "Tail") TSubclassOf<ATailCharacter> BotPawnClass;

	/** 꼬리 순서. i의 목표 = Chain[(i+1)%N], 추격자 = Chain[(i-1+N)%N]. 서버 전용 */
	UPROPERTY() TArray<TObjectPtr<ATailPlayerState>> Chain;
	/** 탈락 순서 (결과 화면 순위용) */
	UPROPERTY() TArray<int32> EliminationOrder;
	FTimerHandle ReturnTimer;

	int32 NextTailNumber = 0;
	FTimerHandle CountdownTimer;
	FTimerHandle EliminationCheckTimer;

	UPROPERTY() TArray<TObjectPtr<ATailPlayerState>> DisplayOrder;
	void PushDisplayOrder();
};
