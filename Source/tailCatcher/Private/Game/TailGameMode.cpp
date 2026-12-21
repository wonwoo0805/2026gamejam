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
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogTail, Log, All);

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
		if (PS->IsAlive() && IsMatchInProgress())
		{
			EliminatePlayer(PS); // 나간 사람은 탈락 처리
			CheckWinCondition();
		}
		else
		{
			RemoveFromChain(PS);
		}
	}
	Super::Logout(Exiting);
}

void ATailGameMode::StartTailMatch()
{
	ATailGameState* GS = GetGameState<ATailGameState>();
	if (!GS || GS->GetMatchPhase() != ETailMatchPhase::Lobby)
	{
		UE_LOG(LogTail, Warning, TEXT("StartTailMatch: 로비 상태가 아니라서 무시"));
		return;
	}
	if (!Config)
	{
		UE_LOG(LogTail, Error, TEXT("StartTailMatch: BP_TailGameMode에 Config(DataAsset)가 지정되지 않음"));
	}

	SpawnBotsToFill();
	SpawnVendingMachines();
	InitPlayersForMatch();
	BuildChain();
	BeginCountdown();
}

bool ATailGameMode::IsMatchInProgress() const
{
	const ATailGameState* GS = GetGameState<ATailGameState>();
	return GS && GS->GetMatchPhase() == ETailMatchPhase::InProgress;
}

// ===== 판정 (TODO) =====
void ATailGameMode::ResolveCatch(ATailCharacter* Attacker, ATailCharacter* Victim)
{
	ATailPlayerState* AttackerPS = Attacker ? Attacker->GetTailPlayerState() : nullptr;
	ATailPlayerState* VictimPS = Victim ? Victim->GetTailPlayerState() : nullptr;
	if (!AttackerPS || !VictimPS || !AttackerPS->IsAlive() || !VictimPS->IsAlive()) return;
	if (!IsMatchInProgress()) return; // 로비, 카운트다운 중에는 판정 없음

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
	// 0초가 되어도 여기서 바로 탈락시키지 않는다. ResolveCatch 도중 Pawn이 사라지는 걸 막기 위해
	// 0.1초 간격의 CheckEliminations가 처리한다.
	PS->AuthSetRemainingTime(After, IsMatchInProgress() && PS->IsAlive());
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
	TArray<APlayerStart*> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Starts.Add(*It);
	}
	if (Starts.Num() == 0) return FTransform::Identity;
	return Starts[FMath::RandRange(0, Starts.Num() - 1)]->GetActorTransform();
}

// ===== 내부 =====
void ATailGameMode::AssignIdentity(ATailPlayerState* PS)
{
	if (!PS || PS->GetTailNumber() != INDEX_NONE) return; // 이미 부여됨
	const int32 Number = NextTailNumber++;
	FLinearColor Color = FLinearColor::MakeRandomColor();
	if (Config && Config->PlayerColors.IsValidIndex(Number)) Color = Config->PlayerColors[Number];
	PS->AuthInitIdentity(Number, Color);
}

void ATailGameMode::SpawnBotsToFill()
{
	const int32 Humans = GameState ? GameState->PlayerArray.Num() : 0;
	const int32 MinP = Config ? Config->MinPlayers : 4;
	const int32 MaxP = Config ? Config->MaxPlayers : 8;
	const int32 Target = FMath::Clamp(Config ? Config->FillBotsTo : MinP, MinP, MaxP);

	for (int32 i = Humans; i < Target; ++i)
	{
		SpawnBot();
	}
}

ATailAIController* ATailGameMode::SpawnBot()
{
	if (!BotControllerClass || !BotPawnClass) return nullptr;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ATailAIController* AI = GetWorld()->SpawnActor<ATailAIController>(BotControllerClass, FTransform::Identity, Params);
	if (!AI) return nullptr;

	const FTransform SpawnAt = FindRandomSpawnTransform();
	ATailCharacter* Pawn = GetWorld()->SpawnActor<ATailCharacter>(BotPawnClass, SpawnAt, Params);
	if (!Pawn)
	{
		AI->Destroy();
		return nullptr;
	}
	AI->Possess(Pawn);

	if (ATailPlayerState* PS = AI->GetPlayerState<ATailPlayerState>())
	{
		PS->SetIsABot(true);
		PS->SetPlayerName(FString::Printf(TEXT("Bot %d"), NextTailNumber));
		AssignIdentity(PS);
	}
	else
	{
		UE_LOG(LogTail, Error, TEXT("봇에 PlayerState가 없음: TailAIController 생성자에 bWantsPlayerState = true 확인"));
	}
	return AI;
}

void ATailGameMode::SpawnVendingMachines()
{
	if (!VendingMachineClass) return;

	// 맵에 TargetPoint 등을 놓고 Actor Tags에 VendingSpawnTag(기본 "VendingSpawn")를 붙여 둔다
	TArray<AActor*> Points;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(VendingSpawnTag)) Points.Add(*It);
	}
	for (int32 i = Points.Num() - 1; i > 0; --i)
	{
		Points.Swap(i, FMath::RandRange(0, i));
	}

	const int32 Count = FMath::Min(Points.Num(), Config ? Config->VendingMachineCount : 6);
	for (int32 i = 0; i < Count; ++i)
	{
		GetWorld()->SpawnActor<AVendingMachine>(VendingMachineClass, Points[i]->GetActorTransform());
	}
}

void ATailGameMode::InitPlayersForMatch()
{
	const float StartTime = Config ? Config->StartingTime : 120.f;
	for (APlayerState* RawPS : GameState->PlayerArray)
	{
		ATailPlayerState* PS = Cast<ATailPlayerState>(RawPS);
		if (!PS) continue;

		AssignIdentity(PS);
		PS->AuthSetAlive(true);
		PS->AuthSetRemainingTime(StartTime, false); // 카운트다운 동안은 멈춤

		if (ATailCharacter* C = Cast<ATailCharacter>(PS->GetPawn()))
		{
			C->GetStats()->AuthInitFromConfig(Config);
		}
	}
}

void ATailGameMode::BuildChain()
{
	Chain.Reset();
	EliminationOrder.Reset();
	for (APlayerState* RawPS : GameState->PlayerArray)
	{
		ATailPlayerState* PS = Cast<ATailPlayerState>(RawPS);
		if (PS && PS->IsAlive() && PS->GetPawn()) Chain.Add(PS);
	}
	ShuffleChain(); // 내부에서 RefreshTargets
	UE_LOG(LogTail, Log, TEXT("꼬리 순서 생성: %d명"), Chain.Num());
}

void ATailGameMode::RemoveFromChain(ATailPlayerState* PS)
{
	if (Chain.Remove(PS) > 0) RefreshTargets();
	if (PS) PS->AuthSetTarget(nullptr);
}

void ATailGameMode::RefreshTargets()
{
	const int32 N = Chain.Num();
	for (int32 i = 0; i < N; ++i)
	{
		if (Chain[i]) Chain[i]->AuthSetTarget(N >= 2 ? Chain[(i + 1) % N].Get() : nullptr);
	}
}

void ATailGameMode::BeginCountdown()
{
	const float Countdown = Config ? Config->CountdownTime : 3.f;
	if (ATailGameState* GS = GetGameState<ATailGameState>())
	{
		GS->AuthSetMatchPhase(ETailMatchPhase::Countdown, Countdown);
	}
	GetWorldTimerManager().SetTimer(CountdownTimer, this, &ATailGameMode::BeginPlaying, FMath::Max(Countdown, 0.01f), false);
}

void ATailGameMode::BeginPlaying()
{
	if (ATailGameState* GS = GetGameState<ATailGameState>())
	{
		GS->AuthSetMatchPhase(ETailMatchPhase::InProgress);
	}
	// 시계 출발
	for (const TObjectPtr<ATailPlayerState>& PS : Chain)
	{
		if (PS) PS->AuthSetRemainingTime(PS->GetRemainingTime(), true);
	}
	GetWorldTimerManager().SetTimer(EliminationCheckTimer, this, &ATailGameMode::CheckEliminations, 0.1f, true);
	UE_LOG(LogTail, Log, TEXT("경기 시작"));
}

void ATailGameMode::CheckEliminations()
{
	if (!IsMatchInProgress()) return;

	const TArray<ATailPlayerState*> Alive = GetAlivePlayers(); // 복사본으로 순회
	for (ATailPlayerState* PS : Alive)
	{
		if (PS->GetRemainingTime() <= 0.f)
		{
			EliminatePlayer(PS);
		}
	}
	CheckWinCondition();
}

void ATailGameMode::EliminatePlayer(ATailPlayerState* PS)
{
	if (!PS || !PS->IsAlive()) return;

	PS->AuthSetRemainingTime(0.f, false);
	PS->AuthSetAlive(false);
	EliminationOrder.Add(PS);
	RemoveFromChain(PS); // 추격자가 탈락자의 목표를 이어받음

	if (ATailGameState* GS = GetGameState<ATailGameState>())
	{
		GS->Multicast_OnEliminated(PS);
	}
	UE_LOG(LogTail, Log, TEXT("탈락: %s"), *PS->GetPlayerName());

	// Pawn 정리: 사람은 관전, 봇은 컨트롤러만 남김
	APawn* Pawn = PS->GetPawn();
	AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (Controller) Controller->UnPossess();
	if (Pawn) Pawn->Destroy();

	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		PC->StartSpectatingOnly(); // TODO: 살아있는 사람 시점 전환은 관전 UI에서
	}
}

void ATailGameMode::CheckWinCondition()
{
	if (!IsMatchInProgress()) return;

	const TArray<ATailPlayerState*> Alive = GetAlivePlayers();
	if (Alive.Num() <= 1)
	{
		EndTailMatch(Alive.Num() == 1 ? Alive[0] : nullptr);
	}
}

void ATailGameMode::EndTailMatch(ATailPlayerState* Winner)
{
	GetWorldTimerManager().ClearTimer(EliminationCheckTimer);

	for (APlayerState* RawPS : GameState->PlayerArray)
	{
		if (ATailPlayerState* PS = Cast<ATailPlayerState>(RawPS))
		{
			PS->AuthSetRemainingTime(PS->GetRemainingTime(), false); // 시계 정지
		}
	}

	if (ATailGameState* GS = GetGameState<ATailGameState>())
	{
		GS->AuthSetMatchPhase(ETailMatchPhase::Ended);
		GS->Multicast_OnMatchEnded(Winner);
	}
	UE_LOG(LogTail, Log, TEXT("경기 종료. 승자: %s"), Winner ? *Winner->GetPlayerName() : TEXT("없음"));
}
