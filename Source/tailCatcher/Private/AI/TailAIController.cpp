#include "AI/TailAIController.h"
#include "Character/TailCharacter.h"
#include "Player/TailPlayerState.h"
#include "Game/TailGameMode.h"
#include "World/VendingMachine.h"

ATailAIController::ATailAIController()
{
	bWantsPlayerState = true; // 없으면 봇이 꼬리 순서에 들어가지 못함
}

void ATailAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// TODO: StateTree/BT 시작
}

ATailCharacter* ATailAIController::GetTailCharacter() const { return Cast<ATailCharacter>(GetPawn()); }

ATailPlayerState* ATailAIController::GetMyTarget() const
{
	const ATailPlayerState* PS = GetPlayerState<ATailPlayerState>();
	return PS ? PS->GetTargetPlayerState() : nullptr;
}

ATailPlayerState* ATailAIController::GetMyChaser() const
{
	const ATailGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATailGameMode>() : nullptr;
	return GM ? GM->GetChaserOf(GetPlayerState<ATailPlayerState>()) : nullptr;
}

bool ATailAIController::IsChaserNear() const
{
	const ATailPlayerState* Chaser = GetMyChaser();
	const APawn* ChaserPawn = Chaser ? Chaser->GetPawn() : nullptr;
	const APawn* MyPawn = GetPawn();
	if (!ChaserPawn || !MyPawn) return false;
	return FVector::Dist(ChaserPawn->GetActorLocation(), MyPawn->GetActorLocation()) <= DangerRadius && LineOfSightTo(ChaserPawn);
}

AVendingMachine* ATailAIController::FindNearestReadyVending() const { return nullptr; } // TODO

bool ATailAIController::BotAttackTarget()
{
	ATailCharacter* C = GetTailCharacter();
	const ATailPlayerState* Target = GetMyTarget();
	const APawn* TargetPawn = Target ? Target->GetPawn() : nullptr;
	if (!C || !TargetPawn) return false;
	FVector Dir = (TargetPawn->GetActorLocation() - C->GetAimLocation()).GetSafeNormal();
	Dir = FMath::VRandCone(Dir, FMath::DegreesToRadians(AimErrorDegrees));
	return C->TryAttack(Dir);
}

bool ATailAIController::BotUseItem(int32 SlotIndex)
{
	ATailCharacter* C = GetTailCharacter();
	return C ? C->TryUseItem(SlotIndex, C->GetAimDirection(), nullptr) : false;
}

bool ATailAIController::BotStartVending(AVendingMachine* Machine)
{
	ATailCharacter* C = GetTailCharacter();
	return C ? C->TryStartVending(Machine) : false;
}

void ATailAIController::BotCancelVending()
{
	if (ATailCharacter* C = GetTailCharacter()) C->CancelVending();
}
