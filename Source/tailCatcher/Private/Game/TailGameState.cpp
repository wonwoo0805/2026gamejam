#include "Game/TailGameState.h"

ATailGameState::ATailGameState()
{
}

void ATailGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
}

float ATailGameState::GetPhaseTimeRemaining() const
{
	return 0.f;
}

void ATailGameState::AuthSetMatchPhase(ETailMatchPhase NewPhase, float PhaseDuration)
{
}

void ATailGameState::Multicast_OnCatch_Implementation(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget)
{
}

void ATailGameState::Multicast_OnEliminated_Implementation(ATailPlayerState* Eliminated)
{
}

void ATailGameState::Multicast_OnChainChanged_Implementation(FName Cause)
{
}

void ATailGameState::Multicast_OnMatchEnded_Implementation(ATailPlayerState* Winner)
{
}

void ATailGameState::OnRep_MatchPhase()
{
}
