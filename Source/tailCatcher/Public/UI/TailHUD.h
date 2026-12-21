#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TailHUD.generated.h"

UCLASS()
class TAILCATCHER_API ATailHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};
