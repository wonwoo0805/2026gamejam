#include "World/VendingMachine.h"
#include "Character/TailCharacter.h"
#include "Items/ItemDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

AVendingMachine::AVendingMachine()
{
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	InteractSphere->SetupAttachment(Mesh);
	InteractSphere->SetSphereRadius(200.f);
}

void AVendingMachine::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVendingMachine, CurrentUser);
	DOREPLIFETIME(AVendingMachine, RefillEndServerTime);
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
	return IsReady() ? 1.f : 0.f; // TODO: 리필 시작 시각 기록 후 비율 계산
}

bool AVendingMachine::AuthBeginUse(ATailCharacter* User)
{
	if (!HasAuthority() || !User || !IsReady()) return false;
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
	if (!HasAuthority() || CurrentUser != User) return nullptr;
	CurrentUser = nullptr;
	RefillEndServerTime = Vending_GetServerNow(GetWorld()) + 30.0; // TODO: Config->VendingRefillTime
	OnRep_CurrentUser();
	Multicast_PlayDispense();
	return RollItem();
}

UItemDefinition* AVendingMachine::RollItem() const { return nullptr; } // TODO: Config->ItemPool 가중치 랜덤

void AVendingMachine::OnRep_CurrentUser() {}
void AVendingMachine::Multicast_PlayDispense_Implementation() {}
