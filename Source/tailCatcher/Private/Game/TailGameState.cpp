#include "Game/TailGameState.h"
#include "Audio/TailAudioSubsystem.h"
#include "Player/TailPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Items/ItemDefinition.h"
#include "Items/ItemEffect.h"
#include "UObject/ConstructorHelpers.h"

// 테스트용 화면 로그. HUD가 생기면 위젯 이벤트로 교체
static void TailScreenLog(const FString& Msg, const FColor& Color = FColor::Yellow)
{
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 4.f, Color, Msg);
}

ATailGameState::ATailGameState()
{
	bReplicates = true;
	// 복제용 오브젝트 이름은 유지하고, 표시 이름과 이미지는 WBP_ItemGuide에 맞춘다.
	auto Add = [this](ETailItem Kind, const TCHAR* Name, const TCHAR* DisplayName, const TCHAR* IconName,
		float Duration = 0.f, EItemTargeting Aim = EItemTargeting::Self)
	{
		UItemDefinition* Item = CreateDefaultSubobject<UItemDefinition>(FName(Name));
		Item->Kind = Kind;
		Item->DisplayName = FText::FromString(DisplayName);
		if (!IsRunningDedicatedServer())
		{
			const FString Path = FString(TEXT("/Game/phbpsb/item_image/")) + IconName;
			ConstructorHelpers::FObjectFinder<UTexture2D> Icon(*Path);
			Item->Icon = Icon.Object;
		}
		Item->Duration = Duration;
		Item->Targeting = Aim;
		Item->EffectClass = UTailBuiltinEffect::StaticClass();
		DefaultItems.Add(Item);
		return Item;
	};
	Add(ETailItem::Fluid, TEXT("Fluid"), TEXT("에너지드링크"), TEXT("energy_drink"), 5.f);
	Add(ETailItem::Teleport, TEXT("Teleport"), TEXT("솜사탕"), TEXT("Cotton_candy_"))->CastTime = 2.f;
	Add(ETailItem::Wadadak, TEXT("Wadadak"), TEXT("와쵸키"), TEXT("wadadak_candy"));
	Add(ETailItem::Banana, TEXT("Banana"), TEXT("바나나"), TEXT("banana"), 0.f, EItemTargeting::AimDirection);
	Add(ETailItem::Reverse, TEXT("Reverse"), TEXT("리버스"), TEXT("reverse_player"));
	Add(ETailItem::Shuffle, TEXT("Shuffle"), TEXT("우주적 리버스"), TEXT("reverse_random_player"));
	Add(ETailItem::Chocolate, TEXT("Chocolate"), TEXT("초코바"), TEXT("choco_bar"));
	Add(ETailItem::Counter, TEXT("Counter"), TEXT("토맛 젤리"), TEXT("vomit_jelly"), 30.f);
	Add(ETailItem::Disguise, TEXT("Disguise"), TEXT("무지개 사탕"), TEXT("rainbow_candy"), 10.f);
	Add(ETailItem::RevealTarget, TEXT("RevealTarget"), TEXT("눈깔사탕"), TEXT("eye_candy"), 10.f);
	Add(ETailItem::Invisible, TEXT("Invisible"), TEXT("이온 음료"), TEXT("Pocari_sweat"), 5.f);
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
	case ETailMatchPhase::InProgress:
		if (auto* Audio = UTailAudioSubsystem::Get(GetWorld())) Audio->StartMatchMusic();
		TailScreenLog(TEXT("경기 시작!"), FColor::Cyan);
		break;
	case ETailMatchPhase::Ended:      TailScreenLog(TEXT("경기 종료"), FColor::Cyan); break;
	default: break;
	}
}

void ATailGameState::Multicast_OnCatch_Implementation(ATailPlayerState* Attacker, ATailPlayerState* Victim, float Amount, bool bCorrectTarget)
{
	if (auto* Audio = UTailAudioSubsystem::Get(GetWorld())) Audio->PlayCatch(Attacker, Victim, bCorrectTarget);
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
	if (auto* Audio = UTailAudioSubsystem::Get(GetWorld())) Audio->PlayChainChange(Cause);
	OnChainChanged(Cause);
	const UItemDefinition* Item = FindObjectFast<UItemDefinition>(this, Cause);
	const FString Label = Item ? Item->DisplayName.ToString() : Cause.ToString();
	TailScreenLog(FString::Printf(TEXT("꼬리 순서 변경: %s"), *Label), FColor::Magenta);
}

void ATailGameState::Multicast_OnMatchEnded_Implementation(ATailPlayerState* Winner)
{
	if (auto* Audio = UTailAudioSubsystem::Get(GetWorld())) Audio->EndMatchMusic(Winner != nullptr);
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
