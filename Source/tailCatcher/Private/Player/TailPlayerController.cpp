#include "Player/TailPlayerController.h"

ATailPlayerController::ATailPlayerController()
{
}

void ATailPlayerController::BeginPlay()
{
}

void ATailPlayerController::SetupInputComponent()
{
}

ATailCharacter* ATailPlayerController::GetTailCharacter() const
{
	return nullptr;
}

void ATailPlayerController::HandleMove(const FInputActionValue& Value)
{
}

void ATailPlayerController::HandleLook(const FInputActionValue& Value)
{
}

void ATailPlayerController::HandleAttack(const FInputActionValue& Value)
{
}

void ATailPlayerController::HandleItem1(const FInputActionValue& Value)
{
}

void ATailPlayerController::HandleItem2(const FInputActionValue& Value)
{
}

void ATailPlayerController::HandleInteract(const FInputActionValue& Value)
{
}

void ATailPlayerController::UseItemSlot(int32 SlotIndex)
{
}

AActor* ATailPlayerController::TraceAimActor(float MaxDistance) const
{
	return nullptr;
}
