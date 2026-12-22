#include "Player/TailPlayerState.h"
#include "Audio/TailAudioSubsystem.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/GameStateBase.h"
#include "Items/ItemDefinition.h"
#include "TimerManager.h"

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
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!TimeSync.bRunning || !GS) return TimeSync.TimeAtSync;
	const double Now = FMath::Max(TimeSync.SyncServerTime, GS->GetServerWorldTimeSeconds());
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

void ATailPlayerState::AuthResetInventory(int32 Slots)
{
	if (!HasAuthority()) return;
	Items.Init(nullptr, FMath::Max(0, Slots));
	OnRep_Items();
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
	if (!HasAuthority()) return;
	TimeSync.TimeAtSync = FMath::Max(0.f, NewRemaining);
	TimeSync.SyncServerTime = GS ? GS->GetServerWorldTimeSeconds() : 0.0;
	TimeSync.bRunning = bRunning;
	OnRep_TimeSync();
	ForceNetUpdate();
}

void ATailPlayerState::AuthSetTarget(ATailPlayerState* NewTarget)
{
	if (!HasAuthority() || Target == NewTarget) return;
	Target = NewTarget;
	OnRep_Target();
	ForceNetUpdate();
}

void ATailPlayerState::AuthSetAlive(bool bNewAlive)
{
	if (!HasAuthority() || bAlive == bNewAlive) return;
	bAlive = bNewAlive;
	OnRep_Alive();
	ForceNetUpdate();
}

void ATailPlayerState::AuthSetFakeColor(const FLinearColor& InFakeColor)
{
	if (!HasAuthority()) return;
	FakeColor = InFakeColor;
	bHasFakeColor = true;
	OnRep_Color();
}

void ATailPlayerState::AuthClearFakeColor()
{
	if (!HasAuthority()) return;
	bHasFakeColor = false;
	OnRep_Color();
}

bool ATailPlayerState::AuthAddItem(UItemDefinition* Item)
{
	const int32 Slot = Items.IndexOfByKey(nullptr);
	if (!HasAuthority() || !Item || Slot == INDEX_NONE) return false;
	Items[Slot] = Item;
	OnRep_Items();
	return true;
}

void ATailPlayerState::AuthRemoveItem(int32 SlotIndex)
{
	if (!HasAuthority() || !GetItemInSlot(SlotIndex)) return;
	Items[SlotIndex] = nullptr;
	OnRep_Items();
}

void ATailPlayerState::OnRep_TimeSync() { OnTimeChanged.Broadcast(GetRemainingTime()); }
void ATailPlayerState::OnRep_Target() { OnTargetChanged.Broadcast(Target); }
void ATailPlayerState::OnRep_Items() { OnItemsChanged.Broadcast(); }
void ATailPlayerState::OnRep_Alive() { OnAliveChanged.Broadcast(bAlive); }
void ATailPlayerState::OnRep_Color()
{
	// 실제 색상이나 위장 색상이 바뀌어도 위장이 해제된 순간에만 종료음을 낸다.
	if (bWasDisguised && !bHasFakeColor && GetPawn())
	{
		if (auto* Audio = UTailAudioSubsystem::Get(GetWorld())) Audio->PlayBuffEnd(ETailItem::Disguise, GetPawn()->GetActorLocation());
	}
	bWasDisguised = bHasFakeColor;
	OnColorChanged.Broadcast();
}

void ATailPlayerState::AuthDisguise(const FLinearColor& Color, float Duration)
{
	if (!HasAuthority() || Duration <= 0.f) return;
	AuthSetFakeColor(Color);
	GetWorldTimerManager().SetTimer(DisguiseTimer, this, &ThisClass::AuthClearFakeColor, Duration, false);
}
