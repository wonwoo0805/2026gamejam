#include "Character/TailStatsComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/TailGameConfig.h"

UTailStatsComponent::UTailStatsComponent()
{
	SetIsReplicatedByDefault(true);
}

void UTailStatsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTailStatsComponent, FinalMoveSpeed);
	DOREPLIFETIME_CONDITION(UTailStatsComponent, FinalAttackRange, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTailStatsComponent, FinalAttackCooldown, COND_OwnerOnly);
}

void UTailStatsComponent::AuthInitFromConfig(const UTailGameConfig* Config)
{
	if (!GetOwner()->HasAuthority() || !Config) return;
	BaseStats.Add(ETailStat::MoveSpeed, Config->BaseMoveSpeed);
	BaseStats.Add(ETailStat::AttackRange, Config->AttackRange);
	BaseStats.Add(ETailStat::AttackCooldown, Config->AttackCooldown);
	BaseStats.Add(ETailStat::StealAmount, Config->StealAmount);
	BaseStats.Add(ETailStat::PenaltyAmount, Config->PenaltyAmount);
	RecalculateStats();
}

float UTailStatsComponent::GetStat(ETailStat Stat) const
{
	const float* Base = BaseStats.Find(Stat);
	float Add = 0.f, Mul = 1.f;
	for (const FTailStatModifier& M : Modifiers)
	{
		if (M.Stat == Stat) { Add += M.Additive; Mul *= M.Multiplier; }
	}
	if (Base) return (*Base + Add) * Mul;
	// 클라이언트에서는 원본이 없으므로 복제된 최종값 사용
	switch (Stat)
	{
	case ETailStat::MoveSpeed:      return FinalMoveSpeed;
	case ETailStat::AttackRange:    return FinalAttackRange;
	case ETailStat::AttackCooldown: return FinalAttackCooldown;
	default:                        return 0.f;
	}
}

int32 UTailStatsComponent::AuthAddModifier(ETailStat Stat, float Additive, float Multiplier)
{
	if (!GetOwner()->HasAuthority()) return INDEX_NONE;
	FTailStatModifier M;
	M.Handle = NextHandle++;
	M.Stat = Stat;
	M.Additive = Additive;
	M.Multiplier = Multiplier;
	Modifiers.Add(M);
	RecalculateStats();
	return M.Handle;
}

void UTailStatsComponent::AuthRemoveModifier(int32 Handle)
{
	if (!GetOwner()->HasAuthority()) return;
	Modifiers.RemoveAll([Handle](const FTailStatModifier& M) { return M.Handle == Handle; });
	RecalculateStats();
}

void UTailStatsComponent::RecalculateStats()
{
	FinalMoveSpeed = GetStat(ETailStat::MoveSpeed);
	FinalAttackRange = GetStat(ETailStat::AttackRange);
	FinalAttackCooldown = GetStat(ETailStat::AttackCooldown);
	ApplyMoveSpeed();
}

void UTailStatsComponent::ApplyMoveSpeed()
{
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = FinalMoveSpeed;
	}
}

void UTailStatsComponent::OnRep_MoveSpeed() { ApplyMoveSpeed(); }
