#include "AI/BTTask_FindRoamLocation.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "NavigationSystem.h"

UBTTask_FindRoamLocation::UBTTask_FindRoamLocation()
{
	NodeName = TEXT("Find Roam Location");
	BlackboardKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FindRoamLocation, BlackboardKey));
}

EBTNodeResult::Type UBTTask_FindRoamLocation::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AICon = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	APawn* SelfPawn = AICon ? AICon->GetPawn() : nullptr;
	if (!SelfPawn || !BB) return EBTNodeResult::Failed;

	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!NavSys) return EBTNodeResult::Failed;

	FNavLocation NavLoc;
	if (NavSys->GetRandomReachablePointInRadius(SelfPawn->GetActorLocation(), RoamRadius, NavLoc))
	{
		BB->SetValueAsVector(GetSelectedBlackboardKey(), NavLoc.Location);
		return EBTNodeResult::Succeeded;
	}

	return EBTNodeResult::Failed;
}