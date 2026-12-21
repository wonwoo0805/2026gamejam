#include "AI/TailAIController.h"

ATailAIController::ATailAIController()
{
}

ATailCharacter* ATailAIController::GetTailCharacter() const
{
	return nullptr;
}

ATailPlayerState* ATailAIController::GetMyTarget() const
{
	return nullptr;
}

ATailPlayerState* ATailAIController::GetMyChaser() const
{
	return nullptr;
}

bool ATailAIController::IsChaserNear() const
{
	return false;
}

AVendingMachine* ATailAIController::FindNearestReadyVending() const
{
	return nullptr;
}

bool ATailAIController::BotAttackTarget()
{
	return false;
}

bool ATailAIController::BotUseItem(int32 SlotIndex)
{
	return false;
}

bool ATailAIController::BotStartVending(AVendingMachine* Machine)
{
	return false;
}

void ATailAIController::BotCancelVending()
{
}

void ATailAIController::OnPossess(APawn* InPawn)
{
}
