#include "AI/TailAIController.h"
#include "Character/TailCharacter.h"
#include "Player/TailPlayerState.h"
#include "Game/TailGameMode.h"
#include "World/VendingMachine.h"
#include "BehaviorTree/BehaviorTree.h"

ATailAIController::ATailAIController()
{
	bWantsPlayerState = true; // 없으면 봇이 꼬리 순서에 들어가지 못함
	static ConstructorHelpers::FObjectFinder<UBehaviorTree> Tree(TEXT("/Game/Bot/BT_TailBot.BT_TailBot"));
	BehaviorTree = Tree.Object;
}

void ATailAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (BehaviorTree) RunBehaviorTree(BehaviorTree);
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

ATailCharacter* ATailAIController::FindVisibleTarget(float Range) const
{
	const ATailPlayerState* Target = GetMyTarget();
	const ATailGameMode* GM = GetWorld()->GetAuthGameMode<ATailGameMode>();
	if (!Target || !GM || !GetPawn()) return nullptr;
	ATailCharacter* Best = nullptr;
	for (ATailPlayerState* PS : GM->GetAlivePlayers())
	{
		ATailCharacter* Candidate = Cast<ATailCharacter>(PS->GetPawn());
		if (!Candidate || Candidate == GetPawn() || Candidate->IsInvisible() || PS->GetDisplayColor() != Target->GetTrueColor()) continue;
		const float Distance = GetPawn()->GetDistanceTo(Candidate);
		if (Distance <= Range && LineOfSightTo(Candidate))
		{
			Range = Distance;
			Best = Candidate;
		}
	}
	return Best;
}

ATailCharacter* ATailAIController::FindThreat(float Range) const
{
	const auto* PS = GetMyChaser();
	ATailCharacter* Chaser = PS ? Cast<ATailCharacter>(PS->GetPawn()) : nullptr;
	if (!GetPawn() || !Chaser || Chaser->IsInvisible() || GetPawn()->GetDistanceTo(Chaser) > Range || !LineOfSightTo(Chaser)) return nullptr;
	const FVector TowardMe = (GetPawn()->GetActorLocation() - Chaser->GetActorLocation()).GetSafeNormal2D();
	return FVector::DotProduct(TowardMe, Chaser->GetVelocity().GetSafeNormal2D()) > 0.5 ? Chaser : nullptr;
}

AVendingMachine* ATailAIController::FindNearestReadyVending() const
{
	return GetTailCharacter() ? GetTailCharacter()->FindNearbyVendingMachine(TNumericLimits<float>::Max()) : nullptr;
}

bool ATailAIController::BotAttackTarget()
{
	ATailCharacter* C = GetTailCharacter();
	const ATailCharacter* TargetPawn = FindVisibleTarget(1800.f);
	if (!C || !TargetPawn) return false;
	FVector Dir = (TargetPawn->GetActorLocation() - C->GetAimLocation()).GetSafeNormal();
	Dir = FMath::VRandCone(Dir, FMath::DegreesToRadians(AimErrorDegrees));
	return C->TryAttack(Dir);
}

bool ATailAIController::BotUseItem(int32 SlotIndex)
{
	return UseItemOn(SlotIndex, FindVisibleTarget(1800.f));
}

bool ATailAIController::UseItemOn(int32 Slot, AActor* Target)
{
	ATailCharacter* BotPawn = GetTailCharacter();
	if (!BotPawn) return false;
	const FVector Aim = Target ? (Target->GetActorLocation() - BotPawn->GetAimLocation()).GetSafeNormal() : BotPawn->GetAimDirection();
	return BotPawn->TryUseItem(Slot, Aim, Target);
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
