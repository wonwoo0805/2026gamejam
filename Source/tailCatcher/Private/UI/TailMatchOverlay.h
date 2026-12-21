#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/TailTypes.h"
#include "TailMatchOverlay.generated.h"

class ATailCharacter;
class ATailGameState;
class ATailPlayerState;
class UTailGameConfig;
namespace TailUI { struct FPaint; }

/** Local, input-transparent layer. WBP_HUD still owns the chain ring and catch popups. */
UCLASS()
class UTailMatchOverlay : public UUserWidget
{
	GENERATED_BODY()

public:
	UTailMatchOverlay(const FObjectInitializer& Initializer);

protected:
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
	UPROPERTY()
	TMap<FName, FSlateBrush> Art;

	struct FNotice
	{
		FName Icon;
		FString Label;
		float Remaining;
	};

	TArray<FNotice> Notices;
	TSet<int32> LivingNumbers;
	int32 LastTarget = INDEX_NONE;
	ETailMatchPhase LastPhase = ETailMatchPhase::Lobby;
	TWeakObjectPtr<ATailPlayerState> LastPlayer;

	void Notify(FName Icon, FString Label);
	void DrawHeader(TailUI::FPaint& P, const ATailGameState& Game, const ATailPlayerState& Player) const;
	void DrawInventory(TailUI::FPaint& P, const ATailPlayerState& Player) const;
	void DrawEffects(TailUI::FPaint& P, const ATailCharacter& User, const ATailPlayerState& Player) const;
	void DrawWorld(TailUI::FPaint& P, const ATailGameState& Game, const ATailCharacter& User,
		const ATailPlayerState& Player, const UTailGameConfig& Config) const;
	void DrawResults(TailUI::FPaint& P, const ATailGameState& Game, const ATailPlayerState& Player) const;
};
