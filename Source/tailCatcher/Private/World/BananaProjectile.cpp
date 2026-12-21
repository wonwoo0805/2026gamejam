#include "World/BananaProjectile.h"
#include "Character/TailCharacter.h"
#include "Game/TailGameMode.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"

ABananaProjectile::ABananaProjectile()
{
	bReplicates = true;
	SetReplicateMovement(true);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(15.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Mesh->SetStaticMesh(Ball.Object);
	Mesh->SetRelativeScale3D(FVector(0.24));

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->InitialSpeed = 2000.f;
	Movement->MaxSpeed = 2000.f;
	Movement->ProjectileGravityScale = 0.5f;
	Movement->bAutoActivate = false;
}

void ABananaProjectile::AuthLaunch(ATailCharacter* Thrower, const FVector& Direction)
{
	if (!HasAuthority()) return;
	InstigatorCharacter = Thrower;
	Collision->IgnoreActorWhenMoving(Thrower, true);
	Collision->OnComponentHit.AddDynamic(this, &ABananaProjectile::OnHit);
	Movement->Velocity = Direction.GetSafeNormal() * Movement->InitialSpeed;
	Movement->Activate();
	SetLifeSpan(LifeSeconds);
}

void ABananaProjectile::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!HasAuthority()) return;
	ATailCharacter* Victim = Cast<ATailCharacter>(OtherActor);
	ATailCharacter* Thrower = InstigatorCharacter.Get();
	if (Victim && Thrower && Victim != Thrower)
	{
		if (ATailGameMode* GM = GetWorld()->GetAuthGameMode<ATailGameMode>())
		{
			GM->ResolveCatch(Thrower, Victim);
		}
	}
	Destroy();
}
