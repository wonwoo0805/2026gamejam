#include "Character/TailStatsComponent.h"

UTailStatsComponent::UTailStatsComponent()
{
}

void UTailStatsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
}

void UTailStatsComponent::AuthInitFromConfig(const UTailGameConfig* Config)
{
}

float UTailStatsComponent::GetStat(ETailStat Stat) const
{
	return 0.f;
}

int32 UTailStatsComponent::AuthAddModifier(ETailStat Stat, float Additive, float Multiplier)
{
	return INDEX_NONE;
}

void UTailStatsComponent::AuthRemoveModifier(int32 Handle)
{
}

void UTailStatsComponent::RecalculateStats()
{
}

void UTailStatsComponent::ApplyMoveSpeed()
{
}

void UTailStatsComponent::OnRep_MoveSpeed()
{
}
