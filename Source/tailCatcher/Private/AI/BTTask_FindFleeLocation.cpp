#include "AI/BTTask_FindFleeLocation.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "NavigationSystem.h"

UBTTask_FindFleeLocation::UBTTask_FindFleeLocation()
{
	NodeName = TEXT("Find Flee Location");

	// 부모의 BlackboardKey는 결과 저장용(MoveLocation)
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
	FVector AwayDir = SelfLoc - Chaser->GetActorLocation();
	AwayDir.Z = 0.f;
	if (!AwayDir.Normalize())
	{
		AwayDir = -SelfPawn->GetActorForwardVector();
	}

	// 정면이 벽이면 좌우로 각도를 틀어가며 도망 지점 탐색
	const float TestAngles[] = { 0.f, 60.f, -60.f, 110.f, -110.f };
	FNavLocation NavLoc;

	for (float Angle : TestAngles)
	{
		const FVector CandidateDir = AwayDir.RotateAngleAxis(Angle, FVector::UpVector);
		const FVector TargetOrigin = SelfLoc + CandidateDir * FleeDistance;

		if (NavSys->GetRandomPointInNavigableRadius(TargetOrigin, SearchRadius, NavLoc))
		{
			// 구석에 끼어서 제자리 찍는 상황 방지
			if (FVector::Dist2D(SelfLoc, NavLoc.Location) > 150.f)
			{
				BB->SetValueAsVector(GetSelectedBlackboardKey(), NavLoc.Location);
				return EBTNodeResult::Succeeded;
			}
		}
	}

	// 완전 구석에 몰렸으면 현재 위치 기준 도달 가능한 아무 곳으로라도 탈출
	if (NavSys->GetRandomReachablePointInRadius(SelfLoc, FleeDistance, NavLoc))
	{
		BB->SetValueAsVector(GetSelectedBlackboardKey(), NavLoc.Location);
		return EBTNodeResult::Succeeded;
	}

	return EBTNodeResult::Failed;
}