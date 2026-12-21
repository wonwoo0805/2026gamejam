#include "Character/TailCharacter.h"

ATailCharacter::ATailCharacter()
{
}

void ATailCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
}

bool ATailCharacter::TryAttack(const FVector& AimDir)
{
	return false;
}

bool ATailCharacter::TryUseItem(int32 SlotIndex, const FVector& AimDir, AActor* TargetActor)
{
	return false;
}

bool ATailCharacter::TryStartVending(AVendingMachine* Machine)
{
	return false;
}

void ATailCharacter::CancelVending()
{
}

bool ATailCharacter::CanAct() const
{
	return false;
}

bool ATailCharacter::IsStunned() const
{
	return false;
}

bool ATailCharacter::IsCasting() const
{
	return false;
}

bool ATailCharacter::IsVending() const
{
	return false;
}

bool ATailCharacter::IsInvincible() const
{
	return false;
}

bool ATailCharacter::IsInvisible() const
{
	return false;
}

float ATailCharacter::GetAttackCooldownRemaining() const
{
	return 0.f;
}

ATailPlayerState* ATailCharacter::GetTailPlayerState() const
{
	return nullptr;
}

FVector ATailCharacter::GetAimLocation() const
{
	return FVector::ZeroVector;
}

FVector ATailCharacter::GetAimDirection() const
{
	return FVector::ZeroVector;
}

AVendingMachine* ATailCharacter::FindNearbyVendingMachine() const
{
	return nullptr;
}

void ATailCharacter::Server_Attack_Implementation(FVector_NetQuantizeNormal AimDir)
{
}

void ATailCharacter::Server_UseItem_Implementation(int32 SlotIndex, FVector_NetQuantizeNormal AimDir, AActor* TargetActor)
{
}

void ATailCharacter::Server_StartVending_Implementation(AVendingMachine* Machine)
{
}

void ATailCharacter::Server_CancelVending_Implementation()
{
}

void ATailCharacter::AuthOnHit(ATailCharacter* Attacker)
{
}

void ATailCharacter::AuthTeleportTo(const FVector& Location, const FRotator& Rotation)
{
}

void ATailCharacter::Multicast_PlayAttack_Implementation()
{
}

void ATailCharacter::Client_PlayTeleportFade_Implementation()
{
}

void ATailCharacter::BeginPlay()
{
}

void ATailCharacter::PossessedBy(AController* NewController)
{
}

void ATailCharacter::OnRep_PlayerState()
{
}

void ATailCharacter::ApplyColorFromPlayerState()
{
}

void ATailCharacter::HandleColorChanged()
{
}

void ATailCharacter::HandleStatusChanged(uint8 OldFlags, uint8 NewFlags)
{
}

void ATailCharacter::OnVendingComplete()
{
}

void ATailCharacter::OnItemCastComplete()
{
}
