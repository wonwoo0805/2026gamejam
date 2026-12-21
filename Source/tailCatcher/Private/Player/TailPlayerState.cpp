#include "Player/TailPlayerState.h"

ATailPlayerState::ATailPlayerState()
{
}

void ATailPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
}

float ATailPlayerState::GetRemainingTime() const
{
	return 0.f;
}

UItemDefinition* ATailPlayerState::GetItemInSlot(int32 SlotIndex) const
{
	return nullptr;
}

bool ATailPlayerState::HasEmptySlot() const
{
	return false;
}

FLinearColor ATailPlayerState::GetDisplayColor() const
{
	return FLinearColor::White;
}

void ATailPlayerState::AuthInitIdentity(int32 InNumber, const FLinearColor& InColor)
{
}

void ATailPlayerState::AuthSetRemainingTime(float NewRemaining, bool bRunning)
{
}

void ATailPlayerState::AuthSetTarget(ATailPlayerState* NewTarget)
{
}

void ATailPlayerState::AuthSetAlive(bool bNewAlive)
{
}

void ATailPlayerState::AuthSetFakeColor(const FLinearColor& InFakeColor)
{
}

void ATailPlayerState::AuthClearFakeColor()
{
}

bool ATailPlayerState::AuthAddItem(UItemDefinition* Item)
{
	return false;
}

void ATailPlayerState::AuthRemoveItem(int32 SlotIndex)
{
}

void ATailPlayerState::OnRep_TimeSync()
{
}

void ATailPlayerState::OnRep_Target()
{
}

void ATailPlayerState::OnRep_Items()
{
}

void ATailPlayerState::OnRep_Alive()
{
}

void ATailPlayerState::OnRep_Color()
{
}
