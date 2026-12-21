#include "Game/TailGameMode.h"

ATailGameMode::ATailGameMode()
{
}

void ATailGameMode::PostLogin(APlayerController* NewPlayer)
{
}

void ATailGameMode::Logout(AController* Exiting)
{
}

void ATailGameMode::StartTailMatch()
{
}

void ATailGameMode::ResolveCatch(ATailCharacter* Attacker, ATailCharacter* Victim)
{
}

float ATailGameMode::ModifyTime(ATailPlayerState* PS, float Delta, ETimeChangeReason Reason, AActor* InInstigator)
{
	return 0.f;
}

float ATailGameMode::TransferTime(ATailPlayerState* From, ATailPlayerState* To, float Amount, ETimeChangeReason Reason)
{
	return 0.f;
}

ATailPlayerState* ATailGameMode::GetChaserOf(const ATailPlayerState* PS) const
{
	return nullptr;
}

TArray<ATailPlayerState*> ATailGameMode::GetAlivePlayers() const
{
	return {};
}

void ATailGameMode::ReverseChain()
{
}

void ATailGameMode::ShuffleChain()
{
}

FTransform ATailGameMode::FindRandomSpawnTransform() const
{
	return FTransform::Identity;
}

void ATailGameMode::AssignIdentity(ATailPlayerState* PS)
{
}

void ATailGameMode::SpawnBotsToFill()
{
}

ATailAIController* ATailGameMode::SpawnBot()
{
	return nullptr;
}

void ATailGameMode::SpawnVendingMachines()
{
}

void ATailGameMode::InitPlayersForMatch()
{
}

void ATailGameMode::BuildChain()
{
}

void ATailGameMode::RemoveFromChain(ATailPlayerState* PS)
{
}

void ATailGameMode::RefreshTargets()
{
}

void ATailGameMode::BeginCountdown()
{
}

void ATailGameMode::BeginPlaying()
{
}

void ATailGameMode::CheckEliminations()
{
}

void ATailGameMode::EliminatePlayer(ATailPlayerState* PS)
{
}

void ATailGameMode::CheckWinCondition()
{
}

void ATailGameMode::EndTailMatch(ATailPlayerState* Winner)
{
}
