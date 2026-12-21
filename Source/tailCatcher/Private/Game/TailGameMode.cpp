#include "Game/TailGameMode.h"
#include "Game/TailGameState.h"
#include "Player/TailPlayerState.h"
#include "Player/TailPlayerController.h"
#include "Character/TailCharacter.h"
#include "Character/TailStatsComponent.h"
#include "Character/TailStatusComponent.h"
#include "AI/TailAIController.h"
#include "World/VendingMachine.h"
#include "Core/TailGameConfig.h"
#include "Algo/Reverse.h"

ATailGameMode::ATailGameMode()
{
	DefaultPawnClass = ATailCharacter::StaticClass();
	PlayerControllerClass = ATailPlayerController::StaticClass();
	PlayerStateClass = ATailPlayerState::StaticClass();
	GameStateClass = ATailGameState::StaticClass();
	BotControllerClass = ATailAIController::StaticClass();
	BotPawnClass = ATailCharacter::StaticClass();
	// 블루프린트 자식(BP_TailGameMode)에서 BP 캐릭터, Config 에셋을 지정하세요.
}

void ATailGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (ATailPlayerState* PS = NewPlayer ? NewPlayer->GetPlayerState<ATailPlayerState>() : nullptr)
	{
		AssignIdentity(PS);
	}
}

void ATailGameMode::Logout(AController* Exiting)
{
	if (ATailPlayerState* PS = Exiting ? Exiting->GetPlayerState<ATailPlayerState>() : nullptr)
	{
		RemoveFromChain(PS);
	}
	Super::Logout(Exiting);
}

void ATailGameMode::StartTailMatch()
{
	// TODO: SpawnBotsToFill -> SpawnVendingMachines -> InitPlayersForMatch -> BuildChain -> BeginCountdown
}

// ===== 판정 (TODO) =====
void ATailGameMode::ResolveCatch(ATailCharacter* Attacker, ATailCharacter* Victim)
{
	ATailPlayerState* AttackerPS = Attacker ? Attacker->GetTailPlayerState() : nullptr;
	ATailPlayerState* VictimPS = Victim ? Victim->GetTailPlayerState() : nullptr;
	if (!AttackerPS || !VictimPS || !AttackerPS->IsAlive() || !VictimPS->IsAlive()) return;

	// 1) 무적이면 아무 일 없음
	if (Victim->IsInvincible()) return;

	ATailGameState* GS = GetGameState<ATailGameState>();
	const bool bCorrectTarget = AttackerPS->GetTargetPlayerState() == VictimPS;

	// 2) 반격 함정: 나를 쫓는 사람이 잡으면 공격자 5초 스턴 후 강제 이동, 함정 소멸
	if (bCorrectTarget && Victim->GetStatus()->HasStatus(ETailStatus::Counter))
	{
		Victim->GetStatus()->AuthRemoveStatus(ETailStatus::Counter);
		Attacker->GetStatus()->AuthAddStatus(ETailStatus::Stunned, 5.f, Victim);
		const FTransform Spawn = FindRandomSpawnTransform();
		Attacker->AuthTeleportTo(Spawn.GetLocation(), Spawn.Rotator());
		return;
	}

	// 3) 시간 이동: 목표면 빼앗고, 아니면 패널티를 내줌
	float Moved = 0.f;
	if (bCorrectTarget)
	{
		Moved = TransferTime(VictimPS, AttackerPS, Attacker->GetStats()->GetStat(ETailStat::StealAmount), ETimeChangeReason::Steal);
	}
	else
	{
		Moved = TransferTime(AttackerPS, VictimPS, Attacker->GetStats()->GetStat(ETailStat::PenaltyAmount), ETimeChangeReason::Penalty);
	}

	// 4) 맞은 사람: 피격 가속, 뽑기/캐스팅 취소
	Victim->AuthOnHit(Attacker);

	if (GS) GS->Multicast_OnCatch(AttackerPS, VictimPS, Moved, bCorrectTarget);
}

float ATailGameMode::ModifyTime(ATailPlayerState* PS, float Delta, ETimeChangeReason Reason, AActor* InInstigator)
{
	if (!PS) return 0.f;
	const float Before = PS->GetRemainingTime();
	const float After = FMath::Max(0.f, Before + Delta);
	PS->AuthSetRemainingTime(After, true);
	return After - Before;
}

float ATailGameMode::TransferTime(ATailPlayerState* From, ATailPlayerState* To, float Amount, ETimeChangeReason Reason)
{
	if (!From || !To || Amount <= 0.f) return 0.f;
	const float Moved = FMath::Min(Amount, From->GetRemainingTime());
	ModifyTime(From, -Moved, Reason, To);
	ModifyTime(To, Moved, Reason, From);
	return Moved;
}

// ===== 꼬리 순서 =====
ATailPlayerState* ATailGameMode::GetChaserOf(const ATailPlayerState* PS) const
{
	const int32 N = Chain.Num();
	const int32 Index = Chain.IndexOfByKey(PS);
	if (N < 2 || Index == INDEX_NONE) return nullptr;
	return Chain[(Index - 1 + N) % N];
}

TArray<ATailPlayerState*> ATailGameMode::GetAlivePlayers() const
{
	TArray<ATailPlayerState*> Result;
	for (const TObjectPtr<ATailPlayerState>& PS : Chain)
	{
		if (PS && PS->IsAlive()) Result.Add(PS);
	}
	return Result;
}

void ATailGameMode::ReverseChain()
{
	Algo::Reverse(Chain);
	RefreshTargets();
}

void ATailGameMode::ShuffleChain()
{
	for (int32 i = Chain.Num() - 1; i > 0; --i)
	{
		Chain.Swap(i, FMath::RandRange(0, i));
	}
	RefreshTargets();
}

FTransform ATailGameMode::FindRandomSpawnTransform() const
{
	// TODO: PlayerStart 중 무작위
	return FTransform::Identity;
}

// ===== 내부 =====
void ATailGameMode::AssignIdentity(ATailPlayerState* PS)
{
	const int32 Number = NextTailNumber++;
	FLinearColor Color = FLinearColor::MakeRandomColor();
	if (Config && Config->PlayerColors.IsValidIndex(Number)) Color = Config->PlayerColors[Number];
	PS->AuthInitIdentity(Number, Color);
}

void ATailGameMode::SpawnBotsToFill() {}
ATailAIController* ATailGameMode::SpawnBot() { return nullptr; }
void ATailGameMode::SpawnVendingMachines() {}
void ATailGameMode::InitPlayersForMatch() {}

void ATailGameMode::BuildChain()
{
	// TODO: 모든 PlayerState(봇 포함)를 Chain에 넣고 ShuffleChain
}

void ATailGameMode::RemoveFromChain(ATailPlayerState* PS)
{
	if (Chain.Remove(PS) > 0) RefreshTargets();
}

void ATailGameMode::RefreshTargets()
{
	const int32 N = Chain.Num();
	for (int32 i = 0; i < N; ++i)
	{
		if (Chain[i]) Chain[i]->AuthSetTarget(N >= 2 ? Chain[(i + 1) % N].Get() : nullptr);
	}
}

void ATailGameMode::BeginCountdown() {}
void ATailGameMode::BeginPlaying() {}
void ATailGameMode::CheckEliminations() {}
void ATailGameMode::EliminatePlayer(ATailPlayerState* PS) {}
void ATailGameMode::CheckWinCondition() {}
void ATailGameMode::EndTailMatch(ATailPlayerState* Winner) {}
