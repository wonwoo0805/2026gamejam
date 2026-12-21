// TailStatusComponent.h - 무적/스턴/투명/캐스팅/뽑기/피격 가속/반격 상태 관리
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/TailTypes.h"
#include "TailStatusComponent.generated.h"

UCLASS(ClassGroup = (Tail), meta = (BlueprintSpawnableComponent))
class TAILCATCHER_API UTailStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTailStatusComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintPure, Category = "Tail") bool HasStatus(ETailStatus Status) const;
	UFUNCTION(BlueprintPure, Category = "Tail") uint8 GetStatusFlags() const { return StatusFlags; }

	/** 서버: 상태 부여. 이미 있으면 종료 시각을 늦은 쪽으로 연장. Duration <= 0 이면 수동 해제까지 유지 */
	void AuthAddStatus(ETailStatus Status, float Duration, AActor* Source = nullptr);
	/** 서버: 즉시 해제 (반격 발동, 뽑기 취소 등) */
	void AuthRemoveStatus(ETailStatus Status);

	/** 상태가 바뀔 때 (서버와 클라이언트 모두). Character가 연출/이속 수정치를 여기서 처리 */
	UPROPERTY(BlueprintAssignable) FOnTailStatusChanged OnStatusChanged;

protected:
	/** 서버: ActiveStatuses로부터 StatusFlags 재계산 */
	void RebuildFlags();

	UFUNCTION() void OnRep_StatusFlags(uint8 OldFlags);

	/** 서버 전용 원본 */
	UPROPERTY() TArray<FActiveStatus> ActiveStatuses;

	/** 전체 복제 */
	UPROPERTY(ReplicatedUsing = OnRep_StatusFlags) uint8 StatusFlags = 0;
};
