#include "Player/TailPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/GameStateBase.h"
#include "Items/ItemDefinition.h"

ATailPlayerState::ATailPlayerState()
{
	Items.SetNum(2);
}

void ATailPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATailPlayerState, TimeSync);
	DOREPLIFETIME(ATailPlayerState, TailNumber);
	DOREPLIFETIME(ATailPlayerState, TrueColor);
	DOREPLIFETIME(ATailPlayerState, FakeColor);
	DOREPLIFETIME(ATailPlayerState, bHasFakeColor);
	DOREPLIFETIME(ATailPlayerState, bAlive);
	DOREPLIFETIME_CONDITION(ATailPlayerState, Target, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATailPlayerState, Items, COND_OwnerOnly);
}

float ATailPlayerState::GetRemainingTime() const
{
	if (!TimeSync.bRunning) return TimeSync.TimeAtSync;
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	const double Now = GS ? GS->GetServerWorldTimeSeconds() : 0.0;
	return FMath::Max(0.f, TimeSync.TimeAtSync - static_cast<float>(Now - TimeSync.SyncServerTime));
}

UItemDefinition* ATailPlayerState::GetItemInSlot(int32 SlotIndex) const
{
	return Items.IsValidIndex(SlotIndex) ? Items[SlotIndex].Get() : nullptr;
}

bool ATailPlayerState::HasEmptySlot() const
{
	for (const TObjectPtr<UItemDefinition>& Item : Items) { if (!Item) return true; }
	return false;
}

FLinearColor ATailPlayerState::GetDisplayColor() const
{
	return bHasFakeColor ? FakeColor : TrueColor;
}

void ATailPlayerState::AuthInitIdentity(int32 InNumber, const FLinearColor& InColor)
{
	TailNumber = InNumber;
	TrueColor = InColor;
	OnRep_Color();
}

void ATailPlayerState::AuthSetRemainingTime(float NewRemaining, bool bRunning)
{
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	TimeSync.TimeAtSync = FMath::Max(0.f, NewRemaining);
	TimeSync.SyncServerTime = GS ? GS->GetServerWorldTimeSeconds() : 0.0;
	TimeSync.bRunning = bRunning;
	OnRep_TimeSync();
}

void ATailPlayerState::AuthSetTarget(ATailPlayerState* NewTarget) { Target = NewTarget; OnRep_Target(); }
void ATailPlayerState::AuthSetAlive(bool bNewAlive) { bAlive = bNewAlive; OnRep_Alive(); }
void ATailPlayerState::AuthSetFakeColor(const FLinearColor& InFakeColor) { FakeColor = InFakeColor; bHasFakeColor = true; OnRep_Color(); }
void ATailPlayerState::AuthClearFakeColor() { bHasFakeColor = false; OnRep_Color(); }

bool ATailPlayerState::AuthAddItem(UItemDefinition* Item)
{
	for (TObjectPtr<UItemDefinition>& Slot : Items)
	{
		if (!Slot) { Slot = Item; OnRep_Items(); return true; }
	}
	return false;
}

void ATailPlayerState::AuthRemoveItem(int32 SlotIndex)
{
	if (Items.IsValidIndex(SlotIndex)) { Items[SlotIndex] = nullptr; OnRep_Items(); }
}

void ATailPlayerState::OnRep_TimeSync() { OnTimeChanged.Broadcast(GetRemainingTime()); }
void ATailPlayerState::OnRep_Target() { OnTargetChanged.Broadcast(Target); }
void ATailPlayerState::OnRep_Items() { OnItemsChanged.Broadcast(); }
void ATailPlayerState::OnRep_Alive() { OnAliveChanged.Broadcast(bAlive); }
void ATailPlayerState::OnRep_Color() { OnColorChanged.Broadcast(); }
