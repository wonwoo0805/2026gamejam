#include "AI/BTTask_FindFleeLocation.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Navigation/PathFollowingComponent.h"

UBTTask_FindFleeLocation::UBTTask_FindFleeLocation()
{
	NodeName = TEXT("Find Flee Location");
	bNotifyTick = true;

	BlackboardKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FindFleeLocation, BlackboardKey));
	ChaserActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FindFleeLocation, ChaserActorKey), AActor::StaticClass());
}

void UBTTask_FindFleeLocation::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		ChaserActorKey.ResolveSelectedKey(*BBAsset);
	}
}

EBTNodeResult::Type UBTTask_FindFleeLocation::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AICon = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* SelfPawn = AICon ? AICon->GetPawn() : nullptr;
	const AActor* Chaser = BB ? Cast<AActor>(BB->GetValueAsObject(ChaserActorKey.SelectedKeyName)) : nullptr;
	if (!SelfPawn || !Chaser) return EBTNodeResult::Failed;

	FVector BestLoc;
	if (!FindBestFleePoint(AICon, SelfPawn, Chaser, BestLoc))
	{
		return EBTNodeResult::Failed;
	}

	BB->SetValueAsVector(GetSelectedBlackboardKey(), BestLoc);
	AICon->MoveToLocation(BestLoc, 40.f, true, true, false, false);

	FFleeTaskMemory* Mem = CastInstanceNodeMemory<FFleeTaskMemory>(NodeMemory);
	Mem->ReevalTimer = 0.f;
	Mem->StuckTimer = 0.f;
	Mem->LastPos = SelfPawn->GetActorLocation();

	return EBTNodeResult::InProgress;
}

void UBTTask_FindFleeLocation::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AAIController* AICon = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* SelfPawn = AICon ? AICon->GetPawn() : nullptr;
	const AActor* Chaser = BB ? Cast<AActor>(BB->GetValueAsObject(ChaserActorKey.SelectedKeyName)) : nullptr;
	if (!SelfPawn || !Chaser)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	FFleeTaskMemory* Mem = CastInstanceNodeMemory<FFleeTaskMemory>(NodeMemory);
	Mem->ReevalTimer += DeltaSeconds;

	// 끼임 감지: 0.2초 동안 거의 못 움직였으면 즉시 재탐색
	const FVector CurPos = SelfPawn->GetActorLocation();
	if (FVector::Dist2D(CurPos, Mem->LastPos) < 15.f)
	{
		Mem->StuckTimer += DeltaSeconds;
	}
	else
	{
		Mem->StuckTimer = 0.f;
		Mem->LastPos = CurPos;
	}

	const bool bNeedReeval = Mem->ReevalTimer >= ReevalInterval
		|| Mem->StuckTimer >= 0.2f
		|| AICon->GetMoveStatus() == EPathFollowingStatus::Idle;

	if (!bNeedReeval) return;

	Mem->ReevalTimer = 0.f;
	Mem->StuckTimer = 0.f;

	FVector BestLoc;
	if (FindBestFleePoint(AICon, SelfPawn, Chaser, BestLoc))
	{
		BB->SetValueAsVector(GetSelectedBlackboardKey(), BestLoc);
		AICon->MoveToLocation(BestLoc, 40.f, true, true, false, false);
	}
}

EBTNodeResult::Type UBTTask_FindFleeLocation::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (AAIController* AICon = OwnerComp.GetAIOwner())
	{
		AICon->StopMovement();
	}
	return Super::AbortTask(OwnerComp, NodeMemory);
}

bool UBTTask_FindFleeLocation::FindBestFleePoint(AAIController* AICon, const APawn* SelfPawn, const AActor* Chaser, FVector& OutLoc) const
{
	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!NavSys) return false;

	const FVector SelfLoc = SelfPawn->GetActorLocation();
	const FVector ChaserLoc = Chaser->GetActorLocation();
	const FVector Chaser2D(ChaserLoc.X, ChaserLoc.Y, 0.f);

	FVector AwayDir = SelfLoc - ChaserLoc;
	AwayDir.Z = 0.f;
	if (!AwayDir.Normalize())
	{
		AwayDir = -SelfPawn->GetActorForwardVector();
		AwayDir.Z = 0.f;
		AwayDir.Normalize();
	}

	const float CurrentDistToChaser = FVector::Dist2D(SelfLoc, ChaserLoc);

	TArray<FVector> Candidates;
	Candidates.Reserve(18);

	// 좁은 복도·벽 근처에서도 옆으로 미끄러질 수 있게 각도와 최소 거리 완화
	const float TestAngles[] = { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f, 115.f, -115.f };
	FNavLocation NavLoc;

	for (float Angle : TestAngles)
	{
		const FVector CandidateDir = AwayDir.RotateAngleAxis(Angle, FVector::UpVector);
		const FVector RayEnd = SelfLoc + CandidateDir * FleeDistance;

		FVector HitLoc;
		const bool bHitWall = UNavigationSystemV1::NavigationRaycast(GetWorld(), SelfLoc, RayEnd, HitLoc, nullptr, AICon);

		FVector RawCand = RayEnd;
		if (bHitWall)
		{
			const float HitDist = FVector::Dist2D(SelfLoc, HitLoc);
			if (HitDist < 100.f) continue;
			RawCand = SelfLoc + CandidateDir * (HitDist - 50.f);
		}

		if (NavSys->ProjectPointToNavigation(RawCand, NavLoc, FVector(100.f, 100.f, 250.f)))
		{
			Candidates.Add(NavLoc.Location);
		}
	}

	for (int32 i = 0; i < 8; ++i)
	{
		if (NavSys->GetRandomReachablePointInRadius(SelfLoc, FleeDistance, NavLoc))
		{
			Candidates.Add(NavLoc.Location);
		}
	}

	float BestScore = TNumericLimits<float>::Lowest();
	bool bFound = false;

	for (const FVector& Cand : Candidates)
	{
		if (FVector::Dist2D(SelfLoc, Cand) < 120.f) continue;

		UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), SelfLoc, Cand, const_cast<APawn*>(SelfPawn));
		if (!Path || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num() < 2) continue;

		// 미세한 첫 노드 노이즈를 피해서 최소 50cm 이상 떨어진 첫 방향 사용
		FVector FirstTarget = Path->PathPoints[1];
		for (int32 i = 1; i < Path->PathPoints.Num(); ++i)
		{
			if (FVector::Dist2D(SelfLoc, Path->PathPoints[i]) >= 50.f)
			{
				FirstTarget = Path->PathPoints[i];
				break;
			}
		}
		const FVector FirstStepDir = (FirstTarget - SelfLoc).GetSafeNormal2D();
		const float StepDot = FVector::DotProduct(FirstStepDir, AwayDir);

		float MinPathDistToChaser = TNumericLimits<float>::Max();
		for (int32 i = 0; i < Path->PathPoints.Num() - 1; ++i)
		{
			const FVector A(Path->PathPoints[i].X, Path->PathPoints[i].Y, 0.f);
			const FVector B(Path->PathPoints[i + 1].X, Path->PathPoints[i + 1].Y, 0.f);
			MinPathDistToChaser = FMath::Min(MinPathDistToChaser, FMath::PointDistToSegment(Chaser2D, A, B));
		}

		const float EndDistToChaser = FVector::Dist2D(ChaserLoc, Cand);
		float Score = EndDistToChaser + StepDot * 600.f;

		if (StepDot < 0.1f)
		{
			Score -= 1500.f;
		}
		if (MinPathDistToChaser < CurrentDistToChaser - 25.f)
		{
			Score -= 2000.f; // 현재보다 추격자한테 가까워지는 경로 강력 감점
		}

		if (Score > BestScore)
		{
			BestScore = Score;
			OutLoc = Cand;
			bFound = true;
		}
	}

	return bFound;
}