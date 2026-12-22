#include "Audio/TailAudioSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/TailGameState.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Player/TailPlayerState.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

UTailAudioSubsystem::UTailAudioSubsystem()
{
	if (IsRunningDedicatedServer()) return;

	// 생성자에서 하드 참조를 만들어 쿠킹에 포함하고, 재생 시 파일 로드를 피한다.
	auto Load = [](const TCHAR* Name) -> USoundWave*
	{
		const FString Path = FString(TEXT("/Game/NA/")) + Name;
		ConstructorHelpers::FObjectFinder<USoundWave> Asset(*Path);
		return Asset.Object;
	};
	LobbyMusic = Load(TEXT("BGM_Lobby_Loop"));
	MatchMusic = Load(TEXT("BGM_Match_Loop"));
	WinMusic = Load(TEXT("BGM_Win_Loop"));
	Swings = { Load(TEXT("SFX_Swing_01")), Load(TEXT("SFX_Swing_02")), Load(TEXT("SFX_Swing_03")) };
	TimeGain = Load(TEXT("SFX_TimeGain"));
	TimeLoss = Load(TEXT("SFX_TimeLoss"));
	Penalty = Load(TEXT("SFX_Penalty"));
	Reverse = Load(TEXT("SFX_Reverse"));
	CosmicReverse = Load(TEXT("SFX_CosmicReverse"));
	Items.Add(ETailItem::Banana, Load(TEXT("SFX_Banana")));
	Items.Add(ETailItem::Chocolate, Load(TEXT("SFX_Choco")));
	Items.Add(ETailItem::Teleport, Load(TEXT("SFX_CottonCandy")));
	Items.Add(ETailItem::RevealTarget, Load(TEXT("SFX_EyeCandy")));
	Items.Add(ETailItem::Counter, Load(TEXT("SFX_ToJelly")));
	Items.Add(ETailItem::Wadadak, Load(TEXT("SFX_Watchoki")));
	Items.Add(ETailItem::Invisible, Load(TEXT("SFX_IonDrink_Start")));
	Items.Add(ETailItem::Disguise, Load(TEXT("SFX_RainbowCandy_Start")));
	BuffEnds.Add(ETailItem::Invisible, Load(TEXT("SFX_IonDrink_End")));
	BuffEnds.Add(ETailItem::Disguise, Load(TEXT("SFX_RainbowCandy_End")));
}

UTailAudioSubsystem* UTailAudioSubsystem::Get(const UWorld* World)
{
	if (!World || World->IsNetMode(NM_DedicatedServer)) return nullptr;
	return UGameInstance::GetSubsystem<UTailAudioSubsystem>(World->GetGameInstance());
}

void UTailAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Nearby = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& Settings = Nearby->Attenuation;
	Settings.bAttenuate = true;
	Settings.bSpatialize = true;
	Settings.AttenuationShape = EAttenuationShape::Sphere;
	Settings.AttenuationShapeExtents = FVector(200.f, 0.f, 0.f);
	Settings.FalloffDistance = 1300.f; // 2m까지 원음, 15m에서 무음

	FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &ThisClass::OnWorldReady);
	FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &ThisClass::OnWorldLeaving);
}

void UTailAudioSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldInitializedActors.RemoveAll(this);
	FWorldDelegates::OnWorldBeginTearDown.RemoveAll(this);
	if (IsValid(Music)) Music->Stop();
	if (IsValid(FadingMusic)) FadingMusic->Stop();
	Super::Deinitialize();
}

void UTailAudioSubsystem::OnWorldReady(const FActorsInitializedParams& Params)
{
	// 로비는 경기 맵의 대기 단계와 별개의 레벨이며 전용 BP 게임 모드를 쓴다.
	if (Get(Params.World) == this && Params.World->GetMapName().EndsWith(TEXT("Level_Lobby")))
	{
		SetMusic(LobbyMusic);
	}
}

void UTailAudioSubsystem::OnWorldLeaving(UWorld* World)
{
	if (World->GetGameInstance() == GetGameInstance()) SetMusic(nullptr);
}

void UTailAudioSubsystem::SetMusic(USoundWave* Track)
{
	constexpr float FadeSeconds = 1.f;
	if (IsValid(Music))
	{
		if (Music->GetSound() == Track && Music->IsPlaying()) return;
		// 맵이 해제되는 동안에도 페이드가 끝날 때까지 컴포넌트를 유지한다.
		FadingMusic = Music;
		FadingMusic->FadeOut(FadeSeconds, 0.f);
		Music = nullptr;
	}
	if (!Track) return;
	Music = UGameplayStatics::CreateSound2D(GetGameInstance(), Track, 1.f, 1.f, 0.f, nullptr, true, true);
	if (Music) Music->FadeIn(FadeSeconds, 1.f);
}

void UTailAudioSubsystem::StartMatchMusic()
{
	SetMusic(MatchMusic);
}

void UTailAudioSubsystem::EndMatchMusic(bool bHasWinner)
{
	SetMusic(bHasWinner ? WinMusic.Get() : nullptr);
}

void UTailAudioSubsystem::PlayNearby(USoundWave* Sound, const FVector& Location)
{
	if (Sound) UGameplayStatics::PlaySoundAtLocation(GetGameInstance(), Sound, Location, 1.f, 1.f, 0.f, Nearby);
}

void UTailAudioSubsystem::PlaySwing(const FVector& Location)
{
	if (!Swings.IsEmpty()) PlayNearby(Swings[FMath::RandHelper(Swings.Num())], Location);
}

void UTailAudioSubsystem::PlayItem(ETailItem Kind, const FVector& Location)
{
	PlayNearby(Items.FindRef(Kind), Location);
}

void UTailAudioSubsystem::PlayBuffEnd(ETailItem Kind, const FVector& Location)
{
	const ATailGameState* GS = GetGameInstance()->GetWorld()->GetGameState<ATailGameState>();
	if (GS && GS->GetMatchPhase() == ETailMatchPhase::InProgress) PlayNearby(BuffEnds.FindRef(Kind), Location);
}

void UTailAudioSubsystem::PlayChainChange(FName Cause)
{
	if (Cause == TEXT("Reverse")) UGameplayStatics::PlaySound2D(GetGameInstance(), Reverse);
	else if (Cause == TEXT("Shuffle")) UGameplayStatics::PlaySound2D(GetGameInstance(), CosmicReverse);
}

USoundWave* UTailAudioSubsystem::GetCatchSound(const ATailPlayerState* Local, const ATailPlayerState* Attacker,
	const ATailPlayerState* Victim, bool bCorrectTarget) const
{
	if (!Local) return nullptr;
	if (Local == Attacker) return bCorrectTarget ? TimeGain.Get() : Penalty.Get();
	if (Local == Victim && bCorrectTarget) return TimeLoss;
	return nullptr;
}

void UTailAudioSubsystem::PlayCatch(const ATailPlayerState* Attacker, const ATailPlayerState* Victim, bool bCorrectTarget)
{
	for (const ULocalPlayer* Player : GetGameInstance()->GetLocalPlayers())
	{
		const APlayerController* PC = Player->GetPlayerController(GetGameInstance()->GetWorld());
		const auto* Local = PC ? PC->GetPlayerState<ATailPlayerState>() : nullptr;
		if (USoundWave* Sound = GetCatchSound(Local, Attacker, Victim, bCorrectTarget))
		{
			UGameplayStatics::PlaySound2D(PC, Sound);
		}
	}
}
