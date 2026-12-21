// BananaProjectile.h - 원거리 잡기. 명중하면 GameMode::ResolveCatch
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BananaProjectile.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class UStaticMeshComponent;
class ATailCharacter;

UCLASS()
class TAILCATCHER_API ABananaProjectile : public AActor
{
	GENERATED_BODY()

public:
	ABananaProjectile(); // bReplicates = true, SetReplicateMovement(true)

	/** 서버: 던진 사람 기록 후 발사 */
	void AuthLaunch(ATailCharacter* Thrower, const FVector& Direction);

protected:
	UFUNCTION() void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY() TWeakObjectPtr<ATailCharacter> InstigatorCharacter;
	UPROPERTY(EditDefaultsOnly, Category = "Tail") float LifeSeconds = 3.f;
};
