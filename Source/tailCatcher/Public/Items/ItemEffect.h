// ItemEffect.h - 아이템의 실제 동작. 서버에서만 생성, 실행된다.
// 기본 12종은 UTailBuiltinEffect가 처리하며 별도 효과는 이 클래스를 상속해 추가한다.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ItemEffect.generated.h"

class ATailCharacter;
class ATailGameMode;
class UItemDefinition;

USTRUCT(BlueprintType)
struct FItemContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) TObjectPtr<ATailCharacter> User = nullptr;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<UItemDefinition> Definition = nullptr;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<ATailGameMode> GameMode = nullptr;
	UPROPERTY(BlueprintReadOnly) FVector AimDirection = FVector::ForwardVector;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> TargetActor = nullptr;
};

UCLASS(Abstract, Blueprintable)
class TAILCATCHER_API UItemEffect : public UObject
{
	GENERATED_BODY()

public:
	/** 성공한 경우에만 캐릭터가 인벤토리에서 아이템을 제거한다. */
	virtual bool TryExecute(const FItemContext& Context);

	/** 사용 전 검사 (예: 그래플링 훅은 TargetActor가 사거리 안의 생존자여야 함). false면 아이템을 소모하지 않음 */
	UFUNCTION(BlueprintNativeEvent, Category = "Tail|Item") bool CanExecute(const FItemContext& Context) const;
	virtual bool CanExecute_Implementation(const FItemContext& Context) const { return true; }

	/** 캐스팅 완료 후 서버에서 호출 */
	UFUNCTION(BlueprintNativeEvent, Category = "Tail|Item") void Execute(const FItemContext& Context);
	virtual void Execute_Implementation(const FItemContext& Context) {}
};


UCLASS()
class TAILCATCHER_API UTailBuiltinEffect : public UItemEffect
{
	GENERATED_BODY()
public:
	virtual bool TryExecute(const FItemContext& Context) override;
	virtual bool CanExecute_Implementation(const FItemContext& Context) const override;
	virtual void Execute_Implementation(const FItemContext& Context) override;
};
