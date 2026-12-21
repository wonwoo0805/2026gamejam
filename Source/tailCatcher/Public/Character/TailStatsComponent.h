// TailStatsComponent.h - 기본 스탯 + 수정치 합산. 이동 속도는 CharacterMovement에 반영
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TailStatsComponent.generated.h"

class UTailGameConfig;

UENUM(BlueprintType)
enum class ETailStat : uint8
{
	MoveSpeed,
	AttackRange,
	AttackCooldown,
	StealAmount,
	PenaltyAmount
};

USTRUCT()
struct FTailStatModifier
{
	GENERATED_BODY()

	UPROPERTY() int32 Handle = 0;
	UPROPERTY() ETailStat Stat = ETailStat::MoveSpeed;
	UPROPERTY() float Additive = 0.f;     // 예: 유체화 +0.1 은 Multiplier 쪽 +0.1로 처리해도 됨
	UPROPERTY() float Multiplier = 1.f;   // 예: 피격 가속 1.5
};

UCLASS(ClassGroup = (Tail), meta = (BlueprintSpawnableComponent))
class TAILCATCHER_API UTailStatsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTailStatsComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 서버: 매치 시작 시 Config로 기본값 설정 */
	void AuthInitFromConfig(const UTailGameConfig* Config);

	/** 기본값에 수정치를 모두 적용한 최종값 */
	UFUNCTION(BlueprintPure, Category = "Tail") float GetStat(ETailStat Stat) const;

	/** 서버: 수정치 추가. 반환된 핸들로 제거 */
	int32 AuthAddModifier(ETailStat Stat, float Additive, float Multiplier);
	void AuthRemoveModifier(int32 Handle);

protected:
	/** 서버에서 최종값을 다시 계산해 복제 변수에 기록하고 이동 속도 적용 */
	void RecalculateStats();
	void ApplyMoveSpeed();

	UFUNCTION() void OnRep_MoveSpeed();

	// 서버 전용 원본
	UPROPERTY() TMap<ETailStat, float> BaseStats;
	UPROPERTY() TArray<FTailStatModifier> Modifiers;
	int32 NextHandle = 1;

	// 복제되는 최종값
	/** 전체 복제: 클라이언트 이동 예측이 서버와 같아야 보정(러버밴딩)이 없음 */
	UPROPERTY(ReplicatedUsing = OnRep_MoveSpeed) float FinalMoveSpeed = 600.f;
	/** OwnerOnly: UI 표시용 */
	UPROPERTY(Replicated) float FinalAttackRange = 200.f;
	UPROPERTY(Replicated) float FinalAttackCooldown = 2.5f;
};
