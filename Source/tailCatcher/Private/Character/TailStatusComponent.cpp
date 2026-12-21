#include "Character/TailStatusComponent.h"

UTailStatusComponent::UTailStatusComponent()
{
}

void UTailStatusComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
}

void UTailStatusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
}

bool UTailStatusComponent::HasStatus(ETailStatus Status) const
{
	return false;
}

void UTailStatusComponent::AuthAddStatus(ETailStatus Status, float Duration, AActor* Source)
{
}

void UTailStatusComponent::AuthRemoveStatus(ETailStatus Status)
{
}

void UTailStatusComponent::RebuildFlags()
{
}

void UTailStatusComponent::OnRep_StatusFlags(uint8 OldFlags)
{
}
