#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "TailGameInstance.generated.h"

class UTailGameConfig;

UCLASS()
class TAILCATCHER_API UTailGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	/** 방장이 선택한 봇 수를 맵 이동 전에 검증하고 재경기까지 유지한다. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Tail|Lobby", meta = (ExpandBoolAsExecs = "ReturnValue"))
	bool PrepareMatch(int32 RequestedBots, const UTailGameConfig* Config);

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Tail|Lobby")
	int32 BotCount = 0;

	int32 GetPendingHumanCount() const { return PendingHumanCount; }
	void ClearPendingHumanCount() { PendingHumanCount = 0; }

private:
	// ServerTravel 직후 방장만 접속한 상태에서 경기 시작을 누르는 경우에 대비한다.
	int32 PendingHumanCount = 0;
};
