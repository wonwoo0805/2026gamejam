#include "World/VendingMachine.h"

AVendingMachine::AVendingMachine()
{
}

void AVendingMachine::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
}

bool AVendingMachine::IsReady() const
{
	return false;
}

float AVendingMachine::GetRefillProgress() const
{
	return 0.f;
}

bool AVendingMachine::AuthBeginUse(ATailCharacter* User)
{
	return false;
}

void AVendingMachine::AuthCancelUse(ATailCharacter* User)
{
}

UItemDefinition* AVendingMachine::AuthCompleteUse(ATailCharacter* User)
{
	return nullptr;
}

UItemDefinition* AVendingMachine::RollItem() const
{
	return nullptr;
}

void AVendingMachine::OnRep_CurrentUser()
{
}

void AVendingMachine::Multicast_PlayDispense_Implementation()
{
}
