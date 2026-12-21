// TailPlayerController.h - 입력을 받아 Character의 Server RPC로 넘긴다.
// 입력을 여기에 두면 Character에 입력 코드가 없어 봇과 깔끔하게 공유된다.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TailPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class ATailCharacter;
struct FInputActionValue;

UCLASS()
class TAILCATCHER_API ATailPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATailPlayerController();

	/** 테스트용: 호스트만 경기 시작 (P 키) */
	UFUNCTION(Server, Reliable) void Server_RequestStartMatch();

protected:
	virtual void PlayerTick(float DeltaTime) override;
	void CycleSpectator();
	void StartMatch();
	bool bMouseLookMapped = false;
	virtual void BeginPlay() override;           // 로컬 컨트롤러면 MappingContext 추가
	virtual void SetupInputComponent() override; // Enhanced Input 바인딩

	ATailCharacter* GetTailCharacter() const;

	void HandleMove(const FInputActionValue& Value);   // 뽑는 중이면 Server_CancelVending
	void HandleLook(const FInputActionValue& Value);
	void HandleAttack(const FInputActionValue& Value); // 좌클릭
	void HandleItem1(const FInputActionValue& Value);  // 1번 키 -> 슬롯 0
	void HandleItem2(const FInputActionValue& Value);  // 2번 키 -> 슬롯 1
	void HandleInteract(const FInputActionValue& Value); // F: 뽑기 시작 / 다시 누르면 취소
	void HandleDebugStart(const FInputActionValue& Value); // P: 경기 시작 (호스트 전용)

	void UseItemSlot(int32 SlotIndex);
	/** 크로스헤어에 걸린 플레이어 (그래플링 훅 등 AimActor 아이템용) */
	AActor* TraceAimActor(float MaxDistance) const;

	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputMappingContext> DefaultMappingContext;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> LookAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> AttackAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> Item1Action;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> Item2Action;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> InteractAction;
	/** 테스트용 경기 시작 키. 비워 두면 바인딩 안 함 */
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> DebugStartAction;
};
