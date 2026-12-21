#include "Items/ItemEffect.h"
#include "Items/ItemDefinition.h"
#include "Character/TailCharacter.h"
#include "Character/TailStatusComponent.h"
#include "Components/CapsuleComponent.h"
#include "Game/TailGameMode.h"
#include "NavigationSystem.h"
#include "Player/TailPlayerState.h"
#include "TimerManager.h"
#include "World/BananaProjectile.h"

bool UTailBuiltinEffect::CanExecute_Implementation(const FItemContext& Context) const
{
	if (!Context.User || !Context.GameMode || !Context.Definition || !Context.User->HasAuthority()) return false;
	const ATailCharacter* Target = Cast<ATailCharacter>(Context.TargetActor);
	switch (Context.Definition->Kind)
	{
	case ETailItem::Custom: return false;
	case ETailItem::Grapple:
		return Target && Target != Context.User && Target->GetTailPlayerState() && Target->GetTailPlayerState()->IsAlive();
	case ETailItem::RevealTarget: return Context.User->GetTailPlayerState()->GetTargetPlayerState() != nullptr;
	case ETailItem::Teleport: return UNavigationSystemV1::GetCurrent(Context.User->GetWorld()) != nullptr;
	default: return true;
	}
}

bool UItemEffect::TryExecute(const FItemContext& Context)
{
	if (!CanExecute(Context)) return false;
	Execute(Context);
	return true;
}

bool UTailBuiltinEffect::TryExecute(const FItemContext& Context)
{
	if (!Context.Definition) return false;
	if (Context.Definition->Kind != ETailItem::Teleport) return Super::TryExecute(Context);
	if (!CanExecute(Context)) return false;
	ATailCharacter* User = Context.User;
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(User->GetWorld());
	if (!Nav) return false;
	TArray<ATailPlayerState*> Others = Context.GameMode->GetAlivePlayers();
	Others.Remove(User->GetTailPlayerState());
	while (!Others.IsEmpty())
	{
		const int32 Index = FMath::RandHelper(Others.Num());
		APawn* Other = Others[Index]->GetPawn();
		Others.RemoveAtSwap(Index);
		FNavLocation Destination;
		if (!Other || !Nav->GetRandomReachablePointInRadius(Other->GetActorLocation(), 450.f, Destination)) continue;
		Destination.Location.Z += User->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (!User->AuthTeleportTo(Destination.Location, User->GetActorRotation())) continue;
		User->GetStatus()->AuthAddStatus(ETailStatus::Invincible, 1.2f, User);
		return true;
	}
	return false;
}

void UTailBuiltinEffect::Execute_Implementation(const FItemContext& Context)
{
	ATailCharacter* User = Context.User;
	ATailGameMode* GM = Context.GameMode;
	ATailPlayerState* PS = User->GetTailPlayerState();
	UTailStatusComponent* Status = User->GetStatus();
	UWorld* World = User->GetWorld();
	const float Duration = Context.Definition->Duration;
	switch (Context.Definition->Kind)
	{
	case ETailItem::Fluid:
		Status->AuthAddStatus(ETailStatus::Invincible, Duration, User);
		Status->AuthAddStatus(ETailStatus::Fluid, Duration, User);
		break;
	case ETailItem::Counter:
		Status->AuthAddStatus(ETailStatus::Counter, Duration, User);
		break;
	case ETailItem::Invisible:
		Status->AuthAddStatus(ETailStatus::Invisible, Duration, User);
		break;
	case ETailItem::Disguise:
	{
		TArray<ATailPlayerState*> Others = GM->GetAlivePlayers();
		Others.Remove(PS);
		if (Others.IsEmpty()) return;
		ATailPlayerState* Other = Others[FMath::RandHelper(Others.Num())];
		PS->AuthDisguise(Other->GetTrueColor(), Duration);
		break;
	}
	case ETailItem::Wadadak:
	{
		TArray<ATailPlayerState*> Players = GM->GetAlivePlayers();
		Players.RemoveAll([](ATailPlayerState* P) { return P->GetRemainingTime() <= 0.f; });
		if (Players.IsEmpty()) return;
		ATailPlayerState* Recipient = Players[FMath::RandHelper(Players.Num())];
		for (ATailPlayerState* Donor : Players)
		{
			if (Donor != Recipient) GM->TransferTime(Donor, Recipient, 5.f, ETimeChangeReason::Item);
		}
		break;
	}
	case ETailItem::Banana:
	{
		FActorSpawnParameters Params;
		Params.Owner = User;
		Params.Instigator = User;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ABananaProjectile* Projectile = World->SpawnActor<ABananaProjectile>(ABananaProjectile::StaticClass(),
			User->GetAimLocation(), Context.AimDirection.Rotation(), Params))
		{
			Projectile->AuthLaunch(User, Context.AimDirection);
		}
		break;
	}
	case ETailItem::Reverse: GM->ReverseChain(); break;
	case ETailItem::Shuffle: GM->ShuffleChain(); break;
	case ETailItem::Chocolate:
		GM->ModifyTime(PS, FMath::RandRange(-10, 20), ETimeChangeReason::Item, User);
		break;
	case ETailItem::RevealTarget:
		if (User->IsPlayerControlled()) User->Client_RevealTarget(PS->GetTargetPlayerState(), Duration);
		break;
	case ETailItem::Grapple:
	{
		const FVector Offset = Context.TargetActor->GetActorLocation() - User->GetActorLocation();
		const float FlightTime = FMath::Clamp(float(Offset.Size() / 1800.), 0.15f, 0.8f);
		User->LaunchCharacter(Offset / FlightTime - FVector::UpVector * (0.5f * World->GetGravityZ() * FlightTime), true, true);
		if (User->IsPlayerControlled()) User->Client_PlayTeleportFade();
		break;
	}
	default: break;
	}
}
