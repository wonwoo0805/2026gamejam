#include "AI/BTTask_FindFleeLocation.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "NavigationSystem.h"

UBTTask_FindFleeLocation::UBTTask_FindFleeLocation()
{
	NodeName = TEXT("Find Flee Location");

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
	if (!SelfPawn || !BB) return EBTNodeResult::Failed;

	const AActor* Chaser = Cast<AActor>(BB->GetValueAsObject(ChaserActorKey.SelectedKeyName));
	if (!Chaser) return EBTNodeResult::Failed;

	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!NavSys) return EBTNodeResult::Failed;

	const FVector SelfLoc = SelfPawn->GetActorLocation();
	const FVector ChaserLoc = Chaser->GetActorLocation();
	FVector AwayDir = SelfLoc - ChaserLoc;
	AwayDir.Z = 0.f;
	if (!AwayDir.Normalize())
	{
		AwayDir = -SelfPawn->GetActorForwardVector();
	}

	const float CurrentDistToChaser = FVector::Dist2D(SelfLoc, ChaserLoc);
	const float TestAngles[] = { 0.f, 45.f, -45.f, 90.f, -90.f, 130.f, -130.f };
	FNavLocation NavLoc;

	for (float Angle : TestAngles)
	{
		const FVector CandidateDir = AwayDir.RotateAngleAxis(Angle, FVector::UpVector);
		const FVector TargetOrigin = SelfLoc + CandidateDir * FleeDistance;

		if (NavSys->GetRandomPointInNavigableRadius(TargetOrigin, SearchRadius, NavLoc))
		{
			const bool bFarEnough = FVector::Dist2D(SelfLoc, NavLoc.Location) > 250.f;
			const bool bMovingAway = FVector::Dist2D(ChaserLoc, NavLoc.Location) > CurrentDistToChaser;
			if (bFarEnough && bMovingAway)
			{
				BB->SetValueAsVector(GetSelectedBlackboardKey(), NavLoc.Location);
				return EBTNodeResult::Succeeded;
			}
		}
	}

	if (NavSys->GetRandomReachablePointInRadius(SelfLoc, FleeDistance, NavLoc))
	{
		BB->SetValueAsVector(GetSelectedBlackboardKey(), NavLoc.Location);
		return EBTNodeResult::Succeeded;
	}

	return EBTNodeResult::Failed;
}