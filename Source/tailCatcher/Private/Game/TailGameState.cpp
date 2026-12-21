#include "Game/TailGameState.h"
#include "Player/TailPlayerState.h"
#include "Net/UnrealNetwork.h"

ATailGameState::ATailGameState() {}

void ATailGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATailGameState, MatchPhase);
	DOREPLIFETIME(ATailGameState, PhaseEndServerTime);
}

float ATailGameState::GetPhaseTimeRemaining() const
{
	return FMath::Max(0.f, static_cast<float>(PhaseEndServerTime - GetServerWorldTimeSeconds()));
}

void ATailGameState::AuthSetMatchPhase(ETailMatchPhase NewPhase, float PhaseDuration)
{
	MatchPhase = NewPhase;
	PhaseEndServerTime = PhaseDuration > 0.f ? GetServerWorldTimeSeconds() + PhaseDuration : 0.0;
	OnRep_MatchPhase(); // 리슨 서버 호스트용
}

void ATailGameState::OnRep_MatchPhase() { OnMatchPhaseChanged.Broadcast(MatchPhase); }

void ATailGameState::Multicast_OnCatch_Implementation(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget) {}
void ATailGameState::Multicast_OnEliminated_Implementation(ATailPlayerState* Eliminated) {}
void ATailGameState::Multicast_OnChainChanged_Implementation(FName Cause) {}
void ATailGameState::Multicast_OnMatchEnded_Implementation(ATailPlayerState* Winner) {}
