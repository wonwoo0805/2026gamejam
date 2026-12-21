#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TailHUD.generated.h"

class UTailMatchOverlay;

UCLASS()
class TAILCATCHER_API ATailHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTailMatchOverlay> MatchOverlay;
};
