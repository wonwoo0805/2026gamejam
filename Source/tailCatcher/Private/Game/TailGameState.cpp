#include "Game/TailGameState.h"
#include "Player/TailPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Engine/Engine.h"
#include "Items/ItemDefinition.h"
#include "Items/ItemEffect.h"

// 테스트용 화면 로그. HUD가 생기면 위젯 이벤트로 교체
static void TailScreenLog(const FString& Msg, const FColor& Color = FColor::Yellow)
{
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.f, Color, Msg);
}

ATailGameState::ATailGameState()
{
	bReplicates = true;
	// 별도 아이템 풀이 없을 때 사용한다. 인벤토리 복제 시 양쪽에서 같은 이름으로 찾을 수 있어야 한다.
	auto Add = [this](ETailItem Kind, const TCHAR* Name, float Duration = 0.f, EItemTargeting Aim = EItemTargeting::Self)
	{
		UItemDefinition* Item = CreateDefaultSubobject<UItemDefinition>(FName(Name));
		Item->Kind = Kind;
		Item->DisplayName = FText::FromString(Name);
		Item->Duration = Duration;
		Item->Targeting = Aim;
		Item->EffectClass = UTailBuiltinEffect::StaticClass();
		DefaultItems.Add(Item);
		return Item;
	};
	Add(ETailItem::Fluid, TEXT("Fluid"), 5.f);
	Add(ETailItem::Teleport, TEXT("Teleport"))->CastTime = 2.f;
	Add(ETailItem::Wadadak, TEXT("Wadadak"));
	Add(ETailItem::Banana, TEXT("Banana"), 0.f, EItemTargeting::AimDirection);
	Add(ETailItem::Reverse, TEXT("Reverse"));
	Add(ETailItem::Shuffle, TEXT("Shuffle"));
	Add(ETailItem::Chocolate, TEXT("Chocolate"));
	Add(ETailItem::Counter, TEXT("Counter"), 30.f);
	Add(ETailItem::Disguise, TEXT("Disguise"), 10.f);
	Add(ETailItem::RevealTarget, TEXT("RevealTarget"), 10.f);
	Add(ETailItem::Invisible, TEXT("Invisible"), 5.f);
	Add(ETailItem::Grapple, TEXT("Grapple"), 0.f, EItemTargeting::AimActor);
}

void ATailGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATailGameState, MatchPhase);
	DOREPLIFETIME(ATailGameState, PhaseEndServerTime);
	DOREPLIFETIME(ATailGameState, Rankings);
	DOREPLIFETIME(ATailGameState, ChainOrder);
}

float ATailGameState::GetPhaseTimeRemaining() const
{
	return FMath::Max(0.f, static_cast<float>(PhaseEndServerTime - GetServerWorldTimeSeconds()));
}

void ATailGameState::AuthSetMatchPhase(ETailMatchPhase NewPhase, float PhaseDuration)
{
	if (!HasAuthority()) return;
	MatchPhase = NewPhase;
	PhaseEndServerTime = PhaseDuration > 0.f ? GetServerWorldTimeSeconds() + PhaseDuration : 0.0;
	OnRep_MatchPhase(); // 리슨 서버 호스트용
	ForceNetUpdate();
}

void ATailGameState::OnRep_MatchPhase()
{
	OnMatchPhaseChanged.Broadcast(MatchPhase);
	switch (MatchPhase)
	{
	case ETailMatchPhase::Countdown:  TailScreenLog(TEXT("카운트다운 시작"), FColor::Cyan); break;
	case ETailMatchPhase::InProgress: TailScreenLog(TEXT("경기 시작!"), FColor::Cyan); break;
	case ETailMatchPhase::Ended:      TailScreenLog(TEXT("경기 종료"), FColor::Cyan); break;
	default: break;
	}
}

void ATailGameState::Multicast_OnCatch_Implementation(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget)
{
	OnCatch(Attacker, Victim, Amount, bCorrectTarget);
	const FString A = Attacker ? Attacker->GetPlayerName() : TEXT("?");
	const FString V = Victim ? Victim->GetPlayerName() : TEXT("?");
	TailScreenLog(bCorrectTarget
		? FString::Printf(TEXT("%s 가 %s 를 잡음: %.0f초 빼앗음"), *A, *V, Amount)
		: FString::Printf(TEXT("%s 가 %s 를 잘못 침: 패널티 %.0f초"), *A, *V, Amount),
		bCorrectTarget ? FColor::Green : FColor::Red);
	OnCatchEvent.Broadcast(Attacker, Victim, Amount, bCorrectTarget);
}

void ATailGameState::Multicast_OnEliminated_Implementation(ATailPlayerState* Eliminated)
{
	OnEliminated(Eliminated);
	TailScreenLog(FString::Printf(TEXT("탈락: %s"), Eliminated ? *Eliminated->GetPlayerName() : TEXT("?")), FColor::Orange);
}

void ATailGameState::Multicast_OnChainChanged_Implementation(FName Cause)
{
	OnChainChanged(Cause);
	TailScreenLog(FString::Printf(TEXT("꼬리 순서 변경: %s"), *Cause.ToString()), FColor::Magenta);
}

void ATailGameState::Multicast_OnMatchEnded_Implementation(ATailPlayerState* Winner)
{
	OnMatchEnded(Winner);
	TailScreenLog(FString::Printf(TEXT("승자: %s"), Winner ? *Winner->GetPlayerName() : TEXT("없음")), FColor::Cyan);
}

void ATailGameState::AuthSetChainOrder(const TArray<TObjectPtr<ATailPlayerState>>& NewOrder)
{
	if (!HasAuthority()) return;
	ChainOrder = NewOrder;
	OnRep_ChainOrder();
	ForceNetUpdate();
}

void ATailGameState::OnRep_ChainOrder() { OnChainOrderChanged.Broadcast(); }
