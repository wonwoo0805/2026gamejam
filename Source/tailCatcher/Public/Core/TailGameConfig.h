// TailGameConfig.h - 밸런스 수치를 한곳에 모은 DataAsset ("균형" 튜닝 지점)
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TailGameConfig.generated.h"

class UItemDefinition;

UCLASS(BlueprintType)
class TAILCATCHER_API UTailGameConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// --- 시간 ---
	UPROPERTY(EditDefaultsOnly, Category = "Time") float StartingTime = 120.f;
	UPROPERTY(EditDefaultsOnly, Category = "Time") float StealAmount = 10.f;     // 임시값
	UPROPERTY(EditDefaultsOnly, Category = "Time") float PenaltyAmount = 5.f;    // 임시값

	// --- 캐릭터 기본 스탯 ---
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float BaseMoveSpeed = 600.f;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float AttackRange = 200.f;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float AttackRadius = 40.f;   // 스윕 반경 (렉 보정 겸)
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float AttackCooldown = 2.5f; // 피격 가속보다 길게

	// --- 피격 가속 (데드 바이 데이라이트 참고) ---
	UPROPERTY(EditDefaultsOnly, Category = "HitBoost") float HitBoostMultiplier = 1.5f;
	UPROPERTY(EditDefaultsOnly, Category = "HitBoost") float HitBoostDuration = 2.f;

	// --- 자판기 ---
	UPROPERTY(EditDefaultsOnly, Category = "Vending") float VendingChannelTime = 10.f;
	UPROPERTY(EditDefaultsOnly, Category = "Vending") float VendingRefillTime = 30.f;
	UPROPERTY(EditDefaultsOnly, Category = "Vending") float VendingInteractRadius = 200.f;
	UPROPERTY(EditDefaultsOnly, Category = "Vending") int32 VendingMachineCount = 6;
	UPROPERTY(EditDefaultsOnly, Category = "Vending") TArray<TObjectPtr<UItemDefinition>> ItemPool;

	// --- 매치 ---
	UPROPERTY(EditDefaultsOnly, Category = "Match") int32 MinPlayers = 4;
	UPROPERTY(EditDefaultsOnly, Category = "Match") int32 MaxPlayers = 8;
	/** 사람이 이보다 적으면 봇으로 채움 (MinPlayers ~ MaxPlayers) */
	UPROPERTY(EditDefaultsOnly, Category = "Match") int32 FillBotsTo = 4;
	UPROPERTY(EditDefaultsOnly, Category = "Match") float CountdownTime = 3.f;
	UPROPERTY(EditDefaultsOnly, Category = "Match") int32 InventorySlots = 2;

	/** 플레이어 색깔 목록. 번호 순서대로 부여 */
	UPROPERTY(EditDefaultsOnly, Category = "Match") TArray<FLinearColor> PlayerColors;
};
