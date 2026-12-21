#include "Game/TailGameInstance.h"
#include "Core/TailGameConfig.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"

bool UTailGameInstance::PrepareMatch(int32 RequestedBots, const UTailGameConfig* Config)
{
	AGameModeBase* Lobby = GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr;
	if (!Lobby || !Config) return false;

	const int32 Humans = Lobby->GetNumPlayers();
	if (!Config->CanStartWith(Humans, RequestedBots)) return false;

	BotCount = RequestedBots;
	PendingHumanCount = Humans;
	return true;
}
