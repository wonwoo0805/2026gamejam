#pragma once

#include "CoreMinimal.h"
#include "Items/ItemDefinition.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TailAudioSubsystem.generated.h"

class ATailPlayerState;
class UAudioComponent;
class USoundAttenuation;
class USoundWave;
struct FActorsInitializedParams;

/** 로컬 게임 인스턴스마다 음악 한 곡과 효과음의 재생 범위를 관리한다. */
UCLASS()
class UTailAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UTailAudioSubsystem();
	static UTailAudioSubsystem* Get(const UWorld* World);
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void PlaySwing(const FVector& Location);
	void PlayItem(ETailItem Kind, const FVector& Location);
	void PlayBuffEnd(ETailItem Kind, const FVector& Location);
	void PlayChainChange(FName Cause);
	void PlayCatch(const ATailPlayerState* Attacker, const ATailPlayerState* Victim, bool bCorrectTarget);
	void StartMatchMusic();
	void EndMatchMusic(bool bHasWinner);

private:
	void OnWorldReady(const FActorsInitializedParams& Params);
	void OnWorldLeaving(UWorld* World);
	void SetMusic(USoundWave* Track);
	void PlayNearby(USoundWave* Sound, const FVector& Location);
	USoundWave* GetCatchSound(const ATailPlayerState* Local, const ATailPlayerState* Attacker,
		const ATailPlayerState* Victim, bool bCorrectTarget) const;

	UPROPERTY() TObjectPtr<USoundWave> LobbyMusic;
	UPROPERTY() TObjectPtr<USoundWave> MatchMusic;
	UPROPERTY() TObjectPtr<USoundWave> WinMusic;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> FadingMusic;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Nearby;

	UPROPERTY() TArray<TObjectPtr<USoundWave>> Swings;
	UPROPERTY() TMap<ETailItem, TObjectPtr<USoundWave>> Items;
	UPROPERTY() TMap<ETailItem, TObjectPtr<USoundWave>> BuffEnds;
	UPROPERTY() TObjectPtr<USoundWave> Reverse;
	UPROPERTY() TObjectPtr<USoundWave> CosmicReverse;
	UPROPERTY() TObjectPtr<USoundWave> TimeGain;
	UPROPERTY() TObjectPtr<USoundWave> TimeLoss;
	UPROPERTY() TObjectPtr<USoundWave> Penalty;
};
