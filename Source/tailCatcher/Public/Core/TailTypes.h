// TailTypes.h - 프로젝트 전역에서 쓰는 열거형, 구조체, 델리게이트
#pragma once

#include "CoreMinimal.h"
#include "TailTypes.generated.h"

class ATailPlayerState;
class UItemDefinition;

/** 캐릭터 상태 비트 플래그. StatusComponent가 uint8 하나로 복제한다. */
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class ETailStatus : uint8
{
	None       = 0,
	Invincible = 1 << 0,  // 무적 (유체화, 텔레포트 도착)
	Stunned    = 1 << 1,  // 스턴 (반격 함정)
	Invisible  = 1 << 2,  // 투명 (이온 음료)
	Casting    = 1 << 3,  // 아이템 캐스팅 중 (과자 봉지 등)
	Vending    = 1 << 4,  // 자판기에서 뽑는 중 (10초 채널링)
	HitBoost   = 1 << 5,  // 피격 가속
	Counter    = 1 << 6,  // 반격 함정 대기
	Fluid      = 1 << 7,  // 유체화 (이속 증가 + 충돌 해제 연출용)
};
ENUM_CLASS_FLAGS(ETailStatus);

UENUM(BlueprintType)
enum class ETailMatchPhase : uint8
{
	Lobby,
	Countdown,
	InProgress,
	Ended
};

/** 시간 변경 사유. 킬로그, 연출, 디버그용 */
UENUM(BlueprintType)
enum class ETimeChangeReason : uint8
{
	Steal,       // 목표를 잡음 / 잡힘
	Penalty,     // 목표가 아닌 사람을 때림
	Item,        // 초콜릿, 와다닥 등
	Admin        // 초기화, 디버그
};

/** 아이템 사용 시 클라이언트가 보내야 할 조준 정보 */
UENUM(BlueprintType)
enum class EItemTargeting : uint8
{
	Self,          // 조준 불필요
	AimDirection,  // 카메라 방향 (바나나)
	AimActor       // 크로스헤어에 걸린 플레이어 (그래플링 훅)
};

/** 서버 전용: 시간이 걸린 상태 하나 */
USTRUCT()
struct FActiveStatus
{
	GENERATED_BODY()

	UPROPERTY() ETailStatus Type = ETailStatus::None;
	UPROPERTY() double EndServerTime = 0.0;
	UPROPERTY() TWeakObjectPtr<AActor> Source;
};

/** 남은 시간 동기화 값. 세 값이 함께 바뀌어야 하므로 구조체 하나로 복제한다. */
USTRUCT(BlueprintType)
struct FTailTimeSync
{
	GENERATED_BODY()

	/** SyncServerTime 시점의 남은 시간(초) */
	UPROPERTY() float TimeAtSync = 0.f;
	/** GameState->GetServerWorldTimeSeconds() 기준 시각 */
	UPROPERTY() double SyncServerTime = 0.0;
	/** false면 시계가 멈춘 상태 (카운트다운, 탈락 후) */
	UPROPERTY() bool bRunning = false;
};

// UI용 델리게이트
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTailTimeChanged, float, NewRemainingTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTailTargetChanged, ATailPlayerState*, NewTarget);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTailItemsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTailAliveChanged, bool, bAlive);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTailColorChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTailStatusChanged, uint8, OldFlags, uint8, NewFlags);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTailMatchPhaseChanged, ETailMatchPhase, NewPhase);
