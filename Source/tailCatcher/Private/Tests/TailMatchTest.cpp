#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "AI/TailAIController.h"
#include "BrainComponent.h"
#include "UI/TailHUD.h"
#include "Game/TailGameMode.h"
#include "Game/TailGameState.h"
#include "Character/TailCharacter.h"
#include "Character/TailStatsComponent.h"
#include "Character/TailStatusComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/TailGameConfig.h"
#include "Player/TailPlayerState.h"
#include "Items/ItemDefinition.h"
#include "World/VendingMachine.h"

// Run in a fresh standalone Level_Backroom with its default Blueprint game mode.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTailMatchTest, "TailCatcher.Match.Rules",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTailMatchTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	}
	ATailGameMode* GM = World ? World->GetAuthGameMode<ATailGameMode>() : nullptr;
	if (!TestNotNull(TEXT("Tail game mode"), GM) || World->GetNetMode() != NM_Standalone) return false;
	ATailGameState* GS = World->GetGameState<ATailGameState>();
	if (!GS || GS->GetMatchPhase() != ETailMatchPhase::Lobby) return false;
	UTailGameConfig* Config = const_cast<UTailGameConfig*>(GM->GetConfig());
	if (!TestNotNull(TEXT("Config"), Config)) return false;
	const float Countdown = Config->CountdownTime;
	Config->CountdownTime = 0.f;
	GM->StartTailMatch();
	Config->CountdownTime = Countdown;
	const auto Players = GM->GetAlivePlayers();
	if (!TestEqual(TEXT("Bot fill"), Players.Num(), 4)) return false;
	if (!TestEqual(TEXT("Default items"), GS->DefaultItems.Num(), 11)) return false;
	TMap<ETailItem, UItemDefinition*> Items;
	for (UItemDefinition* Item : GS->DefaultItems)
	{
		if (Item) Items.Add(Item->Kind, Item);
	}
	if (!TestEqual(TEXT("Unique item kinds"), Items.Num(), GS->DefaultItems.Num())) return false;
	if (World->GetMapName().EndsWith(TEXT("Level_Backroom")))
	{
		int32 Machines = 0;
		for (TActorIterator<AVendingMachine> It(World); It; ++It) ++Machines;
		TestEqual(TEXT("No immediate vending spawn before the Blueprint timer"), Machines, 0);
	}
	APlayerController* PC = World->GetFirstPlayerController();
	TestTrue(TEXT("HUD assigned"), PC && Cast<ATailHUD>(PC->GetHUD()) != nullptr);
	int32 RunningBots = 0;
	for (TActorIterator<ATailAIController> It(World); It; ++It)
	{
		if (It->GetBrainComponent() && It->GetBrainComponent()->IsRunning()) ++RunningBots;
	}
	TestEqual(TEXT("Bots running behavior trees"), RunningBots, Players.Num() - 1);
	ATailPlayerState* A = Players[0];
	ATailPlayerState* B = Players[1];
	ATailPlayerState* C = Players[2];
	ATailPlayerState* D = Players[3];
	auto* Attacker = CastChecked<ATailCharacter>(A->GetPawn());
	auto* Victim = CastChecked<ATailCharacter>(B->GetPawn());
	TestTrue(TEXT("Can act"), Attacker->CanAct());
	TestEqual(TEXT("Initial target"), A->GetTargetPlayerState(), B);
	TestEqual(TEXT("Chaser"), GM->GetChaserOf(B), A);
	TestTrue(TEXT("Add reverse"), A->AuthAddItem(Items.FindRef(ETailItem::Reverse)));
	TestTrue(TEXT("Use reverse"), Attacker->TryUseItem(0, FVector::ForwardVector, nullptr));
	TestEqual(TEXT("Reverse"), A->GetTargetPlayerState(), D);
	GM->ReverseChain();
	const float Initial = Config->StartingTime;
	GM->ResolveCatch(Attacker, Victim);
	TestEqual(TEXT("Steal"), A->GetRemainingTime(), Initial + Config->StealAmount);
	TestEqual(TEXT("Victim"), B->GetRemainingTime(), Initial - Config->StealAmount);
	TestTrue(TEXT("Boost"), Victim->GetStats()->GetStat(ETailStat::MoveSpeed) > Config->BaseMoveSpeed);
	auto* WrongTarget = CastChecked<ATailCharacter>(C->GetPawn());
	const float SpeedBeforePenalty = WrongTarget->GetStats()->GetStat(ETailStat::MoveSpeed);
	GM->ResolveCatch(Attacker, WrongTarget);
	TestEqual(TEXT("Penalty"), C->GetRemainingTime(), Initial + Config->PenaltyAmount);
	TestEqual(TEXT("Penalty keeps speed"), WrongTarget->GetStats()->GetStat(ETailStat::MoveSpeed), SpeedBeforePenalty);
	TestFalse(TEXT("Penalty grants no boost"), WrongTarget->GetStatus()->HasStatus(ETailStatus::HitBoost));
	TestTrue(TEXT("Penalty allows escape"), WrongTarget->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Overlap);
	Victim->GetStatus()->AuthAddStatus(ETailStatus::Invincible, 1.f);
	const float Before = A->GetRemainingTime();
	GM->ResolveCatch(Attacker, Victim);
	TestEqual(TEXT("Invincibility"), A->GetRemainingTime(), Before);
	Victim->GetStatus()->AuthRemoveStatus(ETailStatus::Invincible);
	TestTrue(TEXT("Add counter"), B->AuthAddItem(Items.FindRef(ETailItem::Counter)));
	TestTrue(TEXT("Use counter"), Victim->TryUseItem(0, FVector::ForwardVector, nullptr));
	GM->ResolveCatch(Attacker, Victim);
	TestTrue(TEXT("Counter stun"), Attacker->IsStunned());
	Attacker->GetStatus()->AuthRemoveStatus(ETailStatus::Stunned);

	UClass* MachineClass = LoadClass<AVendingMachine>(nullptr, TEXT("/Game/NA/BP_Vending.BP_Vending_C"));
	if (!TestNotNull(TEXT("Vending Blueprint"), MachineClass)) return false;
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVendingMachine* Machine = World->SpawnActor<AVendingMachine>(MachineClass, Attacker->GetActorLocation(), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Spawn vending"), Machine)) return false;
	TestTrue(TEXT("Begin vending"), Attacker->TryStartVending(Machine));
	TestFalse(TEXT("Busy"), Machine->IsReady());
	Attacker->AuthOnHit(Victim, false);
	TestTrue(TEXT("Hit cancels vending"), Machine->IsReady());
	// 0초 채널링으로 완료 경로, 기본 아이템 추첨, 리필을 함께 확인한다.
	{
		TGuardValue<float> Instant(Config->VendingChannelTime, 0.f);
		TestTrue(TEXT("Start instant vending"), Attacker->TryStartVending(Machine));
		TestTrue(TEXT("Vending award"), GS->DefaultItems.Contains(A->GetItemInSlot(0)));
		TestTrue(TEXT("Refill started"), !Machine->IsReady() && Machine->GetRefillProgress() < 0.01f);
		A->AuthRemoveItem(0);
	}
	UItemDefinition* Teleport = Items.FindRef(ETailItem::Teleport);
	TestTrue(TEXT("Add cast item"), A->AuthAddItem(Teleport));
	TestTrue(TEXT("Begin cast"), Attacker->TryUseItem(0, FVector::ForwardVector, nullptr));
	Attacker->AuthOnHit(Victim, false);
	TestTrue(TEXT("Interrupted cast keeps item"), !Attacker->IsCasting() && A->GetItemInSlot(0) == Teleport);
	A->AuthRemoveItem(0);
	TestTrue(TEXT("Add fluid"), A->AuthAddItem(Items.FindRef(ETailItem::Fluid)));
	TestTrue(TEXT("Use fluid"), Attacker->TryUseItem(0, FVector::ForwardVector, nullptr));
	TestTrue(TEXT("Effect and consumption"), Attacker->IsInvincible() && !A->GetItemInSlot(0));

	UItemDefinition* Banana = Items.FindRef(ETailItem::Banana);
	TestTrue(TEXT("Add banana"), A->AuthAddItem(Banana));
	TestFalse(TEXT("Reject missing throw direction"), Attacker->TryUseItem(0, FVector::ZeroVector, nullptr));
	TestTrue(TEXT("Invalid aim keeps item"), A->GetItemInSlot(0) == Banana);

	const float Left = B->GetRemainingTime();
	TestEqual(TEXT("Bounded transfer"), GM->TransferTime(B, A, 1000.f), Left);
	TestFalse(TEXT("Expired pawn cannot act"), Victim->CanAct());
	TestEqual(TEXT("Expired clock cannot be revived"), GM->ModifyTime(B, 5.f, ETimeChangeReason::Item), 0.f);

	// 새 GameMode는 판정 중 Pawn을 파괴하지 않고 0.1초 단위로 탈락을 처리한다.
	const int32 WinnerNumber = A->GetTailNumber();
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([this, GM, A, C, D]()
	{
		if (GM->GetAlivePlayers().Num() > 3) return false;
		TestEqual(TEXT("Chain repair"), A->GetTargetPlayerState(), C);
		GM->ModifyTime(C, -1000.f, ETimeChangeReason::Admin);
		const float Expected = A->GetRemainingTime() + D->GetRemainingTime();
		GM->TransferTime(D, A, 1000.f);
		TestEqual(TEXT("Winner clock"), A->GetRemainingTime(), Expected, 0.001f);
		return true;
	}, [this]() { AddError(TEXT("Timed out waiting for elimination")); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([this, GS, WinnerNumber]()
	{
		if (GS->GetMatchPhase() != ETailMatchPhase::Ended) return false;
		TestTrue(TEXT("Rankings"), GS->Rankings.Num() == 4 && GS->Rankings[0] == WinnerNumber);
		return true;
	}, [this]() { AddError(TEXT("Timed out waiting for results")); return true; }));
	return true;
}
#endif
