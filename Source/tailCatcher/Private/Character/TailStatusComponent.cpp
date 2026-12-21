#include "Character/TailStatusComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/GameStateBase.h"

UTailStatusComponent::UTailStatusComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
}

void UTailStatusComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTailStatusComponent, StatusFlags);
}

void UTailStatusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner() || !GetOwner()->HasAuthority() || ActiveStatuses.Num() == 0) return;

	const double Now = GetWorld()->GetTimeSeconds();
	const int32 Removed = ActiveStatuses.RemoveAll([Now](const FActiveStatus& S) { return S.EndServerTime > 0.0 && S.EndServerTime <= Now; });
	if (Removed > 0) RebuildFlags();
}

bool UTailStatusComponent::HasStatus(ETailStatus Status) const
{
	return (StatusFlags & static_cast<uint8>(Status)) != 0;
}

void UTailStatusComponent::AuthAddStatus(ETailStatus Status, float Duration, AActor* Source)
{
	if (!GetOwner()->HasAuthority() || Status == ETailStatus::None) return;
	const double End = Duration > 0.f ? GetWorld()->GetTimeSeconds() + Duration : 0.0;
	for (FActiveStatus& S : ActiveStatuses)
	{
		if (S.Type == Status)
		{
			S.EndServerTime = (End == 0.0 || S.EndServerTime == 0.0) ? 0.0 : FMath::Max(S.EndServerTime, End);
			S.Source = Source;
			return;
		}
	}
	FActiveStatus NewStatus;
	NewStatus.Type = Status;
	NewStatus.EndServerTime = End;
	NewStatus.Source = Source;
	ActiveStatuses.Add(NewStatus);
	RebuildFlags();
}

void UTailStatusComponent::AuthRemoveStatus(ETailStatus Status)
{
	if (!GetOwner()->HasAuthority()) return;
	if (ActiveStatuses.RemoveAll([Status](const FActiveStatus& S) { return S.Type == Status; }) > 0)
	{
		RebuildFlags();
	}
}

void UTailStatusComponent::RebuildFlags()
{
	const uint8 OldFlags = StatusFlags;
	uint8 NewFlags = 0;
	for (const FActiveStatus& S : ActiveStatuses) NewFlags |= static_cast<uint8>(S.Type);
	if (NewFlags == OldFlags) return;
	StatusFlags = NewFlags;
	OnRep_StatusFlags(OldFlags); // 리슨 서버 호스트용
}

void UTailStatusComponent::OnRep_StatusFlags(uint8 OldFlags)
{
	OnStatusChanged.Broadcast(OldFlags, StatusFlags);
}
