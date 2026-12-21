#include "UI/TailHUD.h"

#include "TailMatchOverlay.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void ATailHUD::BeginPlay()
{
	Super::BeginPlay();
	if (!PlayerOwner || !PlayerOwner->IsLocalController()) return;

	// The menu maps own their own Blueprints, even when they share the match game mode.
	const FString Map = GetWorld()->GetMapName();
	if (Map.EndsWith(TEXT("Level_Lobby")) || Map.EndsWith(TEXT("Level_MainMenu"))) return;

	MatchOverlay = CreateWidget<UTailMatchOverlay>(PlayerOwner, UTailMatchOverlay::StaticClass());
	if (MatchOverlay)
	{
		MatchOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		// WBP_HUD is a viewport widget. Keep results above it without editing the Blueprint.
		if (GetGameInstance()->GetNumLocalPlayers() > 1) MatchOverlay->AddToPlayerScreen();
		else MatchOverlay->AddToViewport(1);
	}
}

void ATailHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MatchOverlay)
	{
		MatchOverlay->RemoveFromParent();
		MatchOverlay = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
