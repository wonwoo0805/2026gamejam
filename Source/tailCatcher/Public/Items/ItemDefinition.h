// ItemDefinition.h - 아이템 데이터 (아이템 하나 = 이 에셋 하나 + UItemEffect 하위 클래스 하나)
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/TailTypes.h"
#include "ItemDefinition.generated.h"

class UItemEffect;
class UTexture2D;
class UStaticMesh;

UENUM(BlueprintType)
enum class ETailItem : uint8
{
	Fluid, Teleport, Wadadak, Banana, Reverse, Shuffle, Chocolate, Counter, Disguise, RevealTarget, Invisible,
	Custom = 12 // 기존 에셋의 열거형 값 유지
};

UCLASS(BlueprintType)
class TAILCATCHER_API UItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// GameState가 양쪽에 같은 이름으로 생성한 기본 아이템을 인벤토리와 사용 연출 RPC에서 참조한다.
	virtual bool IsSupportedForNetworking() const override
	{
		return HasAnyFlags(RF_DefaultSubObject) || Super::IsSupportedForNetworking();
	}

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Use") ETailItem Kind = ETailItem::Custom;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display") FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display") FText Description;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display") TObjectPtr<UTexture2D> Icon;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display") TObjectPtr<UStaticMesh> Mesh;

	/** 자판기 뽑기 가중치 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vending") float Weight = 10.f;

	/** 0이면 즉시 발동. 과자 봉지 = 2 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Use") float CastTime = 0.f;
	/** 지속형 효과의 지속시간. 유체화 5, 위장 10, 반격 30 등 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Use") float Duration = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Use") EItemTargeting Targeting = EItemTargeting::Self;
	/** AimActor/AimDirection 아이템의 최대 사거리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Use") float Range = 1500.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Use") TSubclassOf<UItemEffect> EffectClass;
};
