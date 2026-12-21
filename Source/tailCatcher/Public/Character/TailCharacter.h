// TailCharacter.h - 플레이어와 봇이 공유하는 캐릭터 (1인칭)
// 행동 함수(Try*)는 서버에서만 동작한다.
//  - 플레이어: PlayerController -> Server_* RPC -> Try*
//  - 봇:       AIController -> Try* 직접 호출
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/NetSerialization.h"
#include "Core/TailTypes.h"
#include "TailCharacter.generated.h"

class UCameraComponent;
class USkeletalMeshComponent;
class UTailStatsComponent;
class UTailStatusComponent;
class ATailPlayerState;
class AVendingMachine;
class UItemDefinition;

UCLASS()
class TAILCATCHER_API ATailCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ATailCharacter();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ===== 행동 (서버 전용, 첫 줄에서 HasAuthority 확인) =====
	/** 카메라 위치에서 AimDir로 스윕 후 GameMode::ResolveCatch */
	bool TryAttack(const FVector& AimDir);
	/** SlotIndex: 1번 키 = 0, 2번 키 = 1 */
	bool TryUseItem(int32 SlotIndex, const FVector& AimDir, AActor* TargetActor);
	/** 10초 채널링 시작. 완료되면 OnVendingComplete */
	bool TryStartVending(AVendingMachine* Machine);
	/** 뽑기 취소. 진행도는 0으로 */
	void CancelVending();

	// ===== 상태 조회 =====
	/** 살아있고 스턴/캐스팅/뽑기 중이 아님 */
	UFUNCTION(BlueprintPure, Category = "Tail") bool CanAct() const;
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsStunned() const;
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsCasting() const;
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsVending() const;
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsInvincible() const;
	UFUNCTION(BlueprintPure, Category = "Tail") bool IsInvisible() const;
	/** 남은 공격 쿨타임 (UI용) */
	UFUNCTION(BlueprintPure, Category = "Tail") float GetAttackCooldownRemaining() const;
	UFUNCTION(BlueprintPure, Category = "Tail") float GetVendingProgress() const;
	UPROPERTY(BlueprintAssignable, Category = "Tail") FOnTailStatusChanged OnStatusChanged;
	ATailPlayerState* GetRevealedTarget() const { return RevealedTarget.Get(); }
	ATailCharacter* TraceAimCharacter(const FVector& Direction, float Range) const;

	UFUNCTION(BlueprintPure, Category = "Tail") ATailPlayerState* GetTailPlayerState() const;
	UTailStatsComponent* GetStats() const { return Stats; }
	UTailStatusComponent* GetStatus() const { return Status; }

	/** 1인칭 카메라 기준 조준 */
	FVector GetAimLocation() const;
	FVector GetAimDirection() const;
	/** F 키용: 범위 안에서 가장 가까운 사용 가능한 자판기 */
	AVendingMachine* FindNearbyVendingMachine(float MaxDistance = -1.f) const;

	// ===== 플레이어 입구 (Server RPC) =====
	UFUNCTION(Server, Reliable) void Server_Attack(FVector_NetQuantizeNormal AimDir);
	UFUNCTION(Server, Reliable) void Server_UseItem(int32 SlotIndex, FVector_NetQuantizeNormal AimDir, AActor* TargetActor);
	UFUNCTION(Server, Reliable) void Server_StartVending(AVendingMachine* Machine);
	UFUNCTION(Server, Reliable) void Server_CancelVending();

	// ===== 서버가 호출하는 효과 =====
	/** 모든 피격은 통과 및 행동 취소, 올바른 목표 피격만 가속 */
	void AuthOnHit(ATailCharacter* Attacker, bool bCorrectTarget);
	/** 텔레포트 (과자 봉지, 반격 함정의 강제 이동). 화면 페이드는 클라이언트에서 */
	bool AuthTeleportTo(const FVector& Location, const FRotator& Rotation);

	// ===== 연출 =====
	void PlayLocalAttack();
	UFUNCTION(NetMulticast, Unreliable) void Multicast_PlayAttack();
	UFUNCTION(Client, Reliable) void Client_PlayTeleportFade();
	UFUNCTION(Client, Reliable) void Client_RevealTarget(ATailPlayerState* TargetPlayer, float Duration);
	UFUNCTION(NetMulticast, Unreliable) void Multicast_PlayItem(UItemDefinition* Item);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void RevealTarget(ATailPlayerState* TargetPlayer, float Duration);
	UFUNCTION(BlueprintImplementableEvent) void OnTargetRevealed(ATailPlayerState* TargetPlayer, float Duration);
	UFUNCTION(BlueprintImplementableEvent) void OnAttackPlayed();
	UFUNCTION(BlueprintImplementableEvent) void OnItemPlayed(UItemDefinition* Item);
	virtual void PossessedBy(AController* NewController) override;
	/** 클라이언트에서 PlayerState가 Character보다 늦게 도착할 때 */
	virtual void OnRep_PlayerState() override;

	/** PlayerState의 표시 색을 1인칭 팔/3인칭 몸 머티리얼에 적용 */
	void ApplyColorFromPlayerState();
	UFUNCTION() void HandleColorChanged();
	UFUNCTION() void HandleStatusChanged(uint8 OldFlags, uint8 NewFlags);
	UFUNCTION() void UpdatePawnCollision();
	void EndPenaltyPassThrough();

	void OnVendingComplete();
	void OnItemCastComplete();
	/** 캐스팅 중단 (피격, 스턴). 아이템은 슬롯에 그대로 남는다 */
	void CancelItemCast();
	/** 아이템 효과 실행 후 슬롯 비우기 */
	bool ExecuteItem(int32 SlotIndex, const FVector& AimDir, AActor* TargetActor);
	/** 서버에서만 유효. GameMode의 Config */
	const class UTailGameConfig* GetTailConfig() const;

	// --- 컴포넌트 ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UCameraComponent> FirstPersonCamera;
	/** 본인만 보임 (OnlyOwnerSee) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<USkeletalMeshComponent> FirstPersonArms;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UTailStatsComponent> Stats;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UTailStatusComponent> Status;
	// 3인칭 몸은 ACharacter의 GetMesh() 사용, OwnerNoSee 설정

	/** 색을 넣을 머티리얼 파라미터 이름 */
	UPROPERTY(EditDefaultsOnly, Category = "Tail") FName ColorParameterName = TEXT("BodyColor");
	/** F 키로 자판기를 찾는 거리 (클라이언트에서도 써야 해서 Config가 아닌 캐릭터에 둠) */
	UPROPERTY(EditDefaultsOnly, Category = "Tail") float VendingInteractRange = 250.f;
	/** 클라이언트가 보낸 조준 방향이 컨트롤 회전과 이 각도 이상 다르면 거부 */
	UPROPERTY(EditDefaultsOnly, Category = "Tail") float MaxAimErrorDegrees = 30.f;

	// --- 서버 상태 ---
	/** 다음 공격 가능 시각. 쿨타임 UI용으로 본인에게만 복제 */
	UPROPERTY(Replicated) double NextAttackServerTime = 0.0;

	UPROPERTY(Replicated) double VendingEndTime = 0.;
	UPROPERTY(Replicated) float VendingDuration = 0.f;
	FTimerHandle RevealTimer;
	TWeakObjectPtr<ATailPlayerState> RevealedTarget;
	TWeakObjectPtr<AVendingMachine> ActiveVending;
	FTimerHandle VendingTimer;

	int32 PendingItemSlot = INDEX_NONE;
	FVector PendingAimDir = FVector::ZeroVector;
	TWeakObjectPtr<AActor> PendingTargetActor;
	FTimerHandle ItemCastTimer;

	UPROPERTY(ReplicatedUsing = UpdatePawnCollision) bool bPenaltyPassThrough = false;
	FTimerHandle PenaltyPassThroughTimer;

	/** 피격 가속 이속 수정치 핸들 */
	int32 HitBoostModifierHandle = 0;
	int32 FluidModifierHandle = 0;
};
