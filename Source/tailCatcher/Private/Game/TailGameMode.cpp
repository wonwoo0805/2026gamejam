#include "Game/TailGameMode.h"
#include "Game/TailGameInstance.h"
#include "Game/TailGameState.h"
#include "Player/TailPlayerState.h"
#include "Player/TailPlayerController.h"
#include "Character/TailCharacter.h"
#include "Character/TailStatsComponent.h"
#include "Character/TailStatusComponent.h"
#include "AI/TailAIController.h"
#include "UI/TailHUD.h"
#include "TimerManager.h"
#include "Core/TailGameConfig.h"
#include "Algo/Reverse.h"
#include "Engine/NetDriver.h"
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
	HUDClass = ATailHUD::StaticClass();
	Config = CreateDefaultSubobject<UTailGameConfig>(TEXT("DefaultConfig"));
	BotControllerClass = ATailAIController::StaticClass();
	BotPawnClass = ATailCharacter::StaticClass();
	// 블루프린트 자식(BP_TailGameMode)에서 BP 캐릭터, Config 에셋을 지정하세요.
}

void ATailGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty()) return;
	const UTailGameInstance* GI = GetGameInstance<UTailGameInstance>();
	const int32 ReservedBots = GI ? GI->BotCount : 0;
	const int32 MaxHumans = (Config ? Config->MaxPlayers : 8) - ReservedBots;
	if (GetNumPlayers() >= MaxHumans) ErrorMessage = TEXT("Match full");
	else if (GetGameState<ATailGameState>()->GetMatchPhase() != ETailMatchPhase::Lobby) ErrorMessage = TEXT("Match already started");
}

void ATailGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (ATailPlayerState* PS = NewPlayer ? NewPlayer->GetPlayerState<ATailPlayerState>() : nullptr)
	{
		AssignIdentity(PS);
	}
	if (UTailGameInstance* GI = GetGameInstance<UTailGameInstance>(); GI && GetNumPlayers() >= GI->GetPendingHumanCount())
	{
		GI->ClearPendingHumanCount();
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
		UE_LOG(LogTail, Verbose, TEXT("StartTailMatch: 로비 상태가 아니라서 무시"));
		return;
	}
	if (!Config)
	{
		Config = NewObject<UTailGameConfig>(this);
	}

	UTailGameInstance* GI = GetGameInstance<UTailGameInstance>();
	const int32 Bots = GI ? GI->BotCount : 0;
	const int32 Humans = GetNumPlayers();
	// 이동 중 연결이 끊긴 참가자는 서버의 초기 접속 제한 시간이 지나면 기다리지 않는다.
	const UNetDriver* Driver = GetWorld()->GetNetDriver();
	const bool bWaitingForPlayers = GI && Humans < GI->GetPendingHumanCount()
		&& Driver && GetWorld()->GetRealTimeSeconds() < Driver->InitialConnectTimeout;
	if (bWaitingForPlayers || !Config->CanStartWith(Humans, Bots))
	{
		UE_LOG(LogTail, Log, TEXT("경기 시작 대기 (플레이어 %d명, 선택한 봇 %d명)"), Humans, Bots);
		return;
	}

	// 맵 이동 중 아직 캐릭터를 받지 못한 플레이어가 있으면 봇도 생성하지 않는다.
	int32 ReadyHumans = 0;
	int32 ExistingBots = 0;
	for (APlayerState* PS : GS->PlayerArray)
	{
		if (!PS || PS->IsOnlyASpectator()) continue;
		if (!Cast<ATailPlayerState>(PS) || !Cast<ATailCharacter>(PS->GetPawn())) return;
		if (PS->IsABot()) ++ExistingBots;
		else ++ReadyHumans;
	}
	if (ReadyHumans != Humans || ExistingBots > Bots) return;
	if (!SpawnLobbyBots(Bots - ExistingBots)) return;

	if (GI) GI->ClearPendingHumanCount();
	InitPlayersForMatch();
	BuildChain();
	BeginCountdown();
}

bool ATailGameMode::IsMatchInProgress() const
{
	const ATailGameState* GS = GetGameState<ATailGameState>();
	return GS && GS->GetMatchPhase() == ETailMatchPhase::InProgress;
}

// ===== 근접 공격과 바나나가 공유하는 서버 판정 =====
void ATailGameMode::ResolveCatch(ATailCharacter* Attacker, ATailCharacter* Victim)
{
	ATailPlayerState* AttackerPS = Attacker ? Attacker->GetTailPlayerState() : nullptr;
	ATailPlayerState* VictimPS = Victim ? Victim->GetTailPlayerState() : nullptr;
	if (!AttackerPS || !VictimPS || AttackerPS == VictimPS || !Chain.Contains(AttackerPS) || !Chain.Contains(VictimPS)) return;
	// 다음 탈락 검사까지 남은 짧은 시간에도 0초인 참가자는 상호작용할 수 없다.
	if (!AttackerPS->IsAlive() || !VictimPS->IsAlive() || AttackerPS->GetRemainingTime() <= 0.f || VictimPS->GetRemainingTime() <= 0.f) return;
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
		FTimerHandle CounterTimer;
		GetWorldTimerManager().SetTimer(CounterTimer, FTimerDelegate::CreateWeakLambda(Attacker, [this, Attacker]()
		{
			if (!IsMatchInProgress() || !Chain.Contains(Attacker->GetTailPlayerState())) return;
			const FTransform Spawn = FindRandomSpawnTransform();
			Attacker->AuthTeleportTo(Spawn.GetLocation(), Spawn.Rotator());
		}), 5.f, false);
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
		if (ATailAIController* BotAI = Cast<ATailAIController>(Attacker->GetController()))
		{
			BotAI->NotifyWrongTarget(Victim);
		}
	}

	Victim->AuthOnHit(Attacker, bCorrectTarget);

	if (GS) GS->Multicast_OnCatch(AttackerPS, VictimPS, Moved, bCorrectTarget);
}

float ATailGameMode::ModifyTime(ATailPlayerState* PS, float Delta, ETimeChangeReason Reason, AActor* InInstigator)
{
	if (!PS || !PS->IsAlive() || !IsMatchInProgress() || !Chain.Contains(PS) || !FMath::IsFinite(Delta)) return 0.f;
	const float Before = PS->GetRemainingTime();
	if (Before <= 0.f) return 0.f;
	const float After = FMath::Max(0.f, Before + Delta);
	// 0초가 되어도 여기서 바로 탈락시키지 않는다. ResolveCatch 도중 Pawn이 사라지는 걸 막기 위해
	// 0.1초 간격의 CheckEliminations가 처리한다.
	PS->AuthSetRemainingTime(After, IsMatchInProgress() && PS->IsAlive());
	return After - Before;
}

float ATailGameMode::TransferTime(ATailPlayerState* From, ATailPlayerState* To, float Amount, ETimeChangeReason Reason)
{
	if (!From || !To || From == To || !FMath::IsFinite(Amount) || Amount <= 0.f || !IsMatchInProgress()) return 0.f;
	if (!Chain.Contains(From) || !Chain.Contains(To) || !From->IsAlive() || !To->IsAlive() || To->GetRemainingTime() <= 0.f) return 0.f;
	const float Moved = FMath::Min(Amount, From->GetRemainingTime());
	ModifyTime(From, -Moved, Reason, To);
	ModifyTime(To, Moved, Reason, From);
	return Moved;
}

void ATailGameMode::ApplyWatchoki(ATailCharacter* User)
{
	TArray<ATailPlayerState*> Contributors;
	float Total = 0.f;
	for (ATailPlayerState* Player : GetAlivePlayers())
	{
		const float Paid = -ModifyTime(Player, -5.f, ETimeChangeReason::Item, User);
		if (Paid <= 0.f) continue;
		Contributors.Add(Player);
		Total += Paid;
	}
	if (Contributors.IsEmpty()) return;

	// 사용 전부터 0초였던 사람은 제외하되, 이번 차감으로 0초가 된 사람도 당첨될 수 있다.
	ATailPlayerState* Recipient = Contributors[FMath::RandHelper(Contributors.Num())];
	Recipient->AuthSetRemainingTime(Recipient->GetRemainingTime() + Total, true);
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
	Algo::Reverse(DisplayOrder);
	PushDisplayOrder();
	RefreshTargets();
	if (IsMatchInProgress()) GetGameState<ATailGameState>()->Multicast_OnChainChanged(TEXT("Reverse"));
}

void ATailGameMode::ShuffleChain()
{
	for (int32 i = Chain.Num() - 1; i > 0; --i)
	{
		Chain.Swap(i, FMath::RandRange(0, i));
	}
	TArray<TObjectPtr<ATailPlayerState>> Dead;
	for (const TObjectPtr<ATailPlayerState>& PS : DisplayOrder) { if (PS && !Chain.Contains(PS)) Dead.Add(PS); }
	DisplayOrder = Chain;
	DisplayOrder.Append(Dead);
	PushDisplayOrder();
	RefreshTargets();
	if (IsMatchInProgress()) GetGameState<ATailGameState>()->Multicast_OnChainChanged(TEXT("Shuffle"));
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

bool ATailGameMode::SpawnLobbyBots(int32 Count)
{
	TArray<ATailAIController*> Spawned;
	for (int32 i = 0; i < Count; ++i)
	{
		ATailAIController* AI = SpawnBot();
		if (!AI)
		{
			// 일부만 생성된 경우 재시도할 때 중복되지 않도록 되돌린다.
			for (ATailAIController* Bot : Spawned)
			{
				if (APawn* Pawn = Bot->GetPawn()) Pawn->Destroy();
				Bot->Destroy();
			}
			UE_LOG(LogTail, Error, TEXT("봇 생성 실패 (%d/%d)"), i, Count);
			return false;
		}
		Spawned.Add(AI);
	}
	return true;
}

ATailAIController* ATailGameMode::SpawnBot()
{
	if (!BotControllerClass || !BotPawnClass) return nullptr;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ATailAIController* AI = GetWorld()->SpawnActor<ATailAIController>(BotControllerClass, FTransform::Identity, Params);
	if (!AI) return nullptr;

	const FTransform SpawnAt = FindRandomSpawnTransform();
	// 봇 전용 BP가 없으면 플레이어의 메시와 애니메이션을 그대로 사용한다.
	UClass* PawnType = BotPawnClass.Get();
	if (PawnType == ATailCharacter::StaticClass() && DefaultPawnClass && DefaultPawnClass->IsChildOf(ATailCharacter::StaticClass()))
	{
		PawnType = DefaultPawnClass.Get();
	}
	ATailCharacter* Pawn = GetWorld()->SpawnActor<ATailCharacter>(PawnType, SpawnAt, Params);
	if (!Pawn)
	{
		AI->Destroy();
		return nullptr;
	}
	AI->Possess(Pawn);

	ATailPlayerState* PS = AI->GetPlayerState<ATailPlayerState>();
	if (!PS || PS->GetPawn() != Pawn)
	{
		Pawn->Destroy();
		AI->Destroy();
		return nullptr;
	}
	PS->SetIsABot(true);
	return AI;
}

void ATailGameMode::InitPlayersForMatch()
{
	const float StartTime = Config ? Config->StartingTime : 120.f;
	TArray<FLinearColor> Colors = Config->PlayerColors;
	for (int32 i = Colors.Num() - 1; i > 0; --i) Colors.Swap(i, FMath::RandRange(0, i));
	int32 ColorIndex = 0;
	for (APlayerState* RawPS : GameState->PlayerArray)
	{
		ATailPlayerState* PS = Cast<ATailPlayerState>(RawPS);
		if (!PS || PS->IsOnlyASpectator()) continue;

		AssignIdentity(PS);
		if (PS->IsABot()) PS->SetPlayerName(FString::Printf(TEXT("Bot %d"), PS->GetTailNumber()));
		const FLinearColor Color = Colors.IsValidIndex(ColorIndex) ? Colors[ColorIndex++] : FLinearColor::MakeRandomColor();
		PS->AuthInitIdentity(PS->GetTailNumber(), Color);
		PS->AuthSetAlive(true);
		PS->AuthResetInventory(Config->InventorySlots);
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
	DisplayOrder.Reset();
	EliminationOrder.Reset();
	for (APlayerState* RawPS : GameState->PlayerArray)
	{
		ATailPlayerState* PS = Cast<ATailPlayerState>(RawPS);
		if (PS && !PS->IsOnlyASpectator() && PS->IsAlive() && PS->GetPawn()) Chain.Add(PS);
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
	if (Countdown <= 0.f) BeginPlaying();
	else GetWorldTimerManager().SetTimer(CountdownTimer, this, &ATailGameMode::BeginPlaying, Countdown, false);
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
	OnTailMatchStarted();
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
	EliminationOrder.Add(PS->GetTailNumber());
	RemoveFromChain(PS); // 추격자가 탈락자의 목표를 이어받음

	if (ATailGameState* GS = GetGameState<ATailGameState>())
	{
		GS->Multicast_OnEliminated(PS);
	}
	UE_LOG(LogTail, Log, TEXT("탈락: %s"), *PS->GetPlayerName());

	// Pawn 정리: 사람은 관전, 봇은 컨트롤러만 남김
	APawn* Pawn = PS->GetPawn();
	AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (ATailCharacter* Character = Cast<ATailCharacter>(Pawn)) Character->CancelVending();
	if (Controller) Controller->UnPossess();
	if (Pawn) Pawn->Destroy();

	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		PC->StartSpectatingOnly(); // 관전 대상 선택은 로컬 컨트롤러가 담당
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
		// 퇴장한 사람의 PlayerState가 소멸해도 번호로 순위를 표시할 수 있다.
		GS->Rankings.Reset();
		if (Winner)
		{
			GS->Rankings = EliminationOrder;
			GS->Rankings.Add(Winner->GetTailNumber());
			Algo::Reverse(GS->Rankings);
		}
		GS->AuthSetMatchPhase(ETailMatchPhase::Ended, 10.f);
		OnTailMatchEnded();
		GS->Multicast_OnMatchEnded(Winner);
		GetWorldTimerManager().SetTimer(ReturnTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			GetWorld()->ServerTravel(TEXT("?restart"));
		}), 10.f, false);
	}
	UE_LOG(LogTail, Log, TEXT("경기 종료. 승자: %s"), Winner ? *Winner->GetPlayerName() : TEXT("없음"));
}

void ATailGameMode::PushDisplayOrder()
{
	if (ATailGameState* GS = GetGameState<ATailGameState>()) GS->AuthSetChainOrder(DisplayOrder);
}
