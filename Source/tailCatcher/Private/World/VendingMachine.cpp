#include "World/VendingMachine.h"
#include "Character/TailCharacter.h"
#include "Items/ItemDefinition.h"
#include "Items/ItemEffect.h"
#include "Game/TailGameMode.h"
#include "Game/TailGameState.h"
#include "Core/TailGameConfig.h"
#include "Player/TailPlayerState.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

AVendingMachine::AVendingMachine()
{
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(TEXT("/Game/phbpsb/Vending_Machine/VendingMachine.VendingMachine"));
	if (Model.Succeeded()) Mesh->SetStaticMesh(Model.Object);
	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	InteractSphere->SetupAttachment(Mesh);
	InteractSphere->SetSphereRadius(200.f);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AVendingMachine::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVendingMachine, CurrentUser);
	DOREPLIFETIME(AVendingMachine, RefillEndServerTime);
	DOREPLIFETIME(AVendingMachine, RefillDuration);
}

static double Vending_GetServerNow(const UWorld* World)
{
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	return GS ? GS->GetServerWorldTimeSeconds() : 0.0;
}

bool AVendingMachine::IsReady() const
{
	return !IsInUse() && Vending_GetServerNow(GetWorld()) >= RefillEndServerTime;
}

float AVendingMachine::GetRefillProgress() const
{
	if (RefillDuration <= 0.f) return 1.f;
	const double Remaining = RefillEndServerTime - Vending_GetServerNow(GetWorld());
	return FMath::Clamp(1.f - float(Remaining / RefillDuration), 0.f, 1.f);
}

bool AVendingMachine::AuthBeginUse(ATailCharacter* User)
{
	if (!HasAuthority() || !IsValid(User) || !User->CanAct() || !IsReady()) return false;
	CurrentUser = User;
	OnRep_CurrentUser();
	return true;
}

void AVendingMachine::AuthCancelUse(ATailCharacter* User)
{
	if (!HasAuthority() || CurrentUser != User) return;
	CurrentUser = nullptr;
	OnRep_CurrentUser();
}

UItemDefinition* AVendingMachine::AuthCompleteUse(ATailCharacter* User)
{
	if (!HasAuthority() || !User || CurrentUser != User || !User->IsVending()) return nullptr;
	AuthCancelUse(User);
	const ATailGameMode* GM = GetWorld()->GetAuthGameMode<ATailGameMode>();
	const ATailPlayerState* PS = User->GetTailPlayerState();
	if (!GM || !GM->IsMatchInProgress() || !GM->GetConfig() || !PS || !PS->HasEmptySlot()) return nullptr;
	UItemDefinition* Item = RollItem();
	if (!Item) return nullptr;
	RefillDuration = FMath::Max(0.f, GM->GetConfig()->VendingRefillTime);
	RefillEndServerTime = Vending_GetServerNow(GetWorld()) + RefillDuration;
	Multicast_PlayDispense();
	return Item;
}

UItemDefinition* AVendingMachine::RollItem() const
{
	const auto& Pool = GetWorld()->GetAuthGameMode<ATailGameMode>()->GetConfig()->ItemPool;
	const auto& Items = Pool.IsEmpty() ? GetWorld()->GetGameState<ATailGameState>()->DefaultItems : Pool;
	float Total = 0.f;
	UItemDefinition* Pick = nullptr;
	for (UItemDefinition* Item : Items)
	{
		if (!Item || !Item->EffectClass || Item->EffectClass->HasAnyClassFlags(CLASS_Abstract) || Item->Weight <= 0.f) continue;
		Total += Item->Weight;
		if (!Pick || FMath::FRand() * Total < Item->Weight) Pick = Item;
	}
	return Pick;
}

void AVendingMachine::OnRep_CurrentUser()
{
	OnUsageChanged(IsInUse());
}

void AVendingMachine::Multicast_PlayDispense_Implementation()
{
	OnDispensed();
}
