#include "AI/TailAIController.h"
#include "Character/TailCharacter.h"
#include "Character/TailStatsComponent.h"
#include "Player/TailPlayerState.h"
#include "Game/TailGameMode.h"
#include "World/VendingMachine.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BrainComponent.h"

ATailAIController::ATailAIController()
{
	bWantsPlayerState = true;
	static ConstructorHelpers::FObjectFinder<UBehaviorTree> Tree(TEXT("/Game/Bot/BT_TailBot.BT_TailBot"));
	BehaviorTree = Tree.Object;
}

void ATailAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (BehaviorTree) RunBehaviorTree(BehaviorTree);
}

void ATailAIController::OnUnPossess()
{
	Super::OnUnPossess();
	if (UBrainComponent* Brain = GetBrainComponent())
	{
		Brain->StopLogic(TEXT("UnPossessed"));
	}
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

ATailCharacter* ATailAIController::FindVisibleTarget(float Range) const
{
	const ATailPlayerState* Target = GetMyTarget();
	const ATailGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATailGameMode>() : nullptr;
	const ATailCharacter* SelfChar = GetTailCharacter();
	if (!Target || !GM || !SelfChar) return nullptr;

	const double Now = GetWorld()->GetTimeSeconds();

	// 타겟이 바뀌면(셔플/리버스/탈락) 오타격 블랙리스트 초기화
	if (LastTargetPS.Get() != Target)
	{
		IgnoredTargets.Reset();
		LastTargetPS = Target;
	}

	auto IsIgnored = [&](const AActor* Actor)
	{
		const double* Until = IgnoredTargets.Find(TWeakObjectPtr<const AActor>(Actor));
		return Until && Now < *Until;
	};

	// 눈깔사탕(목표 위치 보기)이 켜져 있으면 벽 너머라도 바로 추적
	if (const ATailPlayerState* Revealed = SelfChar->GetRevealedTarget())
	{
		if (Revealed == Target && Revealed->IsAlive())
		{
			if (ATailCharacter* RevealedChar = Cast<ATailCharacter>(Revealed->GetPawn()))
			{
				if (!RevealedChar->IsInvisible())
				{
					CachedTarget = RevealedChar;
					CachedTargetTime = Now;
					return RevealedChar;
				}
			}
		}
	}

	ATailCharacter* Best = nullptr;
	float BestDist = Range;

	for (ATailPlayerState* PS : GM->GetAlivePlayers())
	{
		ATailCharacter* Candidate = Cast<ATailCharacter>(PS->GetPawn());
		if (!Candidate || Candidate == SelfChar || Candidate->IsInvisible() || IsIgnored(Candidate) || PS->GetDisplayColor() != Target->GetTrueColor())
		{
			continue;
		}
		const float Distance = SelfChar->GetDistanceTo(Candidate);
		if (Distance <= BestDist && LineOfSightTo(Candidate))
		{
			BestDist = Distance;
			Best = Candidate;
		}
	}

	if (Best)
	{
		CachedTarget = Best;
		CachedTargetTime = Now;
		return Best;
	}

	// 코너 돌아서 시야가 잠깐 끊겼을 때 짧은 기억 유지
	if (CachedTarget.IsValid() && (Now - CachedTargetTime) <= TargetMemoryDuration)
	{
		ATailCharacter* Remembered = CachedTarget.Get();
		const ATailPlayerState* RemPS = Remembered->GetTailPlayerState();
		if (RemPS && RemPS->IsAlive() && !Remembered->IsInvisible()
			&& !IsIgnored(Remembered)
			&& RemPS->GetDisplayColor() == Target->GetTrueColor()
			&& SelfChar->GetDistanceTo(Remembered) <= Range * 1.25f)
		{
			return Remembered;
		}
	}

	CachedTarget.Reset();
	return nullptr;
}


ATailCharacter* ATailAIController::FindThreat(float Range) const
{
	const ATailPlayerState* PS = GetMyChaser();
	ATailCharacter* Chaser = PS ? Cast<ATailCharacter>(PS->GetPawn()) : nullptr;
	const APawn* SelfPawn = GetPawn();
	if (!SelfPawn || !Chaser || Chaser->IsInvisible())
	{
		CachedChaser.Reset();
		return nullptr;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const float Dist = SelfPawn->GetDistanceTo(Chaser);
	const bool bHasLOS = LineOfSightTo(Chaser);

	if (bHasLOS)
	{
		// 코앞에 붙었으면 멈춰 있어도 무조건 위협
		bool bIsThreat = (Dist <= CloseThreatRange);

		if (!bIsThreat && Dist <= Range)
		{
			const FVector Vel2D = Chaser->GetVelocity().GetSafeNormal2D();
			const FVector TowardMe = (SelfPawn->GetActorLocation() - Chaser->GetActorLocation()).GetSafeNormal2D();
			bIsThreat = !Vel2D.IsNearlyZero() && FVector::DotProduct(TowardMe, Vel2D) > 0.45f;
		}

		if (bIsThreat)
		{
			CachedChaser = Chaser;
			CachedChaserTime = Now;
			return Chaser;
		}
	}

	// 잠깐 기둥 뒤에 숨거나 방향 틀어도 1.5초간은 도망 유지
	if (CachedChaser == Chaser && (Now - CachedChaserTime) <= ThreatMemoryDuration && Dist <= Range * 1.2f)
	{
		return Chaser;
	}

	CachedChaser.Reset();
	return nullptr;
}

AVendingMachine* ATailAIController::FindNearestReadyVending() const
{
	return GetTailCharacter() ? GetTailCharacter()->FindNearbyVendingMachine(TNumericLimits<float>::Max()) : nullptr;
}

bool ATailAIController::TryAttackIfInRange(AActor* Target)
{
	ATailCharacter* C = GetTailCharacter();
	if (!C || !Target || !C->CanAct() || C->GetAttackCooldownRemaining() > 0.f) return false;

	const float AttackRange = C->GetStats() ? C->GetStats()->GetStat(ETailStat::AttackRange) : 220.f;
	const FVector AimOrigin = C->GetAimLocation();
	if (FVector::Dist(AimOrigin, Target->GetActorLocation()) > AttackRange) return false;
	if (!LineOfSightTo(Target)) return false;

	FVector Dir = (Target->GetActorLocation() - AimOrigin).GetSafeNormal();
	const float YawOffset = FMath::RandRange(-AimErrorDegrees, AimErrorDegrees);
	Dir = Dir.RotateAngleAxis(YawOffset, FVector::UpVector);

	SetControlRotation(Dir.Rotation());
	return C->TryAttack(Dir);
}

bool ATailAIController::UseItemOn(int32 Slot, AActor* Target)
{
	ATailCharacter* BotPawn = GetTailCharacter();
	if (!BotPawn) return false;

	FVector Aim = BotPawn->GetAimDirection();
	if (Target)
	{
		Aim = (Target->GetActorLocation() - BotPawn->GetAimLocation()).GetSafeNormal();
		SetControlRotation(Aim.Rotation());
	}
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

void ATailAIController::NotifyWrongTarget(const AActor* WrongActor)
{
	if (!WrongActor || !GetWorld()) return;
	IgnoredTargets.Add(WrongActor, GetWorld()->GetTimeSeconds() + WrongTargetIgnoreDuration);
	if (CachedTarget == WrongActor)
	{
		CachedTarget.Reset();
	}
}