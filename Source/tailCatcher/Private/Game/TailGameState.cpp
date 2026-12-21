#include "Game/TailGameState.h"
#include "Player/TailPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Engine/Engine.h"

// 테스트용 화면 로그. HUD가 생기면 위젯 이벤트로 교체
static void TailScreenLog(const FString& Msg, const FColor& Color = FColor::Yellow)
{
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.f, Color, Msg);
}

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

void ATailGameState::OnRep_MatchPhase()
{
	OnMatchPhaseChanged.Broadcast(MatchPhase);
	switch (MatchPhase)
	{
	case ETailMatchPhase::Countdown:  TailScreenLog(TEXT("카운트다운 시작"), FColor::Cyan); break;
	case ETailMatchPhase::InProgress: TailScreenLog(TEXT("경기 시작!"), FColor::Cyan); break;
	case ETailMatchPhase::Ended:      TailScreenLog(TEXT("경기 종료"), FColor::Cyan); break;
	default: break;
	}
}

void ATailGameState::Multicast_OnCatch_Implementation(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget)
{
	const FString A = Attacker ? Attacker->GetPlayerName() : TEXT("?");
	const FString V = Victim ? Victim->GetPlayerName() : TEXT("?");
	TailScreenLog(bCorrectTarget
		? FString::Printf(TEXT("%s 가 %s 를 잡음: %.0f초 빼앗음"), *A, *V, Amount)
		: FString::Printf(TEXT("%s 가 %s 를 잘못 침: 패널티 %.0f초"), *A, *V, Amount),
		bCorrectTarget ? FColor::Green : FColor::Red);
}

void ATailGameState::Multicast_OnEliminated_Implementation(ATailPlayerState* Eliminated)
{
	TailScreenLog(FString::Printf(TEXT("탈락: %s"), Eliminated ? *Eliminated->GetPlayerName() : TEXT("?")), FColor::Orange);
}

void ATailGameState::Multicast_OnChainChanged_Implementation(FName Cause)
{
	TailScreenLog(FString::Printf(TEXT("꼬리 순서 변경: %s"), *Cause.ToString()), FColor::Magenta);
}

void ATailGameState::Multicast_OnMatchEnded_Implementation(ATailPlayerState* Winner)
{
	TailScreenLog(FString::Printf(TEXT("승자: %s"), Winner ? *Winner->GetPlayerName() : TEXT("없음")), FColor::Cyan);
}
