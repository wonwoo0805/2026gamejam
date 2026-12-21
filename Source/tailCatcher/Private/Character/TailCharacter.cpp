// TailCharacter.cpp - 캐릭터 기본 기능 구현
// 흐름 요약
//  - 공격:   Server_Attack -> TryAttack -> 스윕 -> GameMode::ResolveCatch -> (피격자) AuthOnHit
//  - 자판기: Server_StartVending -> TryStartVending -> 10초 타이머 -> OnVendingComplete -> 슬롯에 추가
//  - 아이템: Server_UseItem -> TryUseItem -> (캐스팅 타이머) -> ExecuteItem -> UItemEffect::Execute
//  - 상태:   StatusComponent 플래그 변경 -> HandleStatusChanged (서버/클라 모두에서 연출, 서버에서 수치)
#include "Character/TailCharacter.h"
#include "Character/TailStatsComponent.h"
#include "Character/TailStatusComponent.h"
#include "Core/TailGameConfig.h"
#include "Game/TailGameMode.h"
#include "Player/TailPlayerState.h"
#include "Items/ItemDefinition.h"
#include "Items/ItemEffect.h"
#include "World/VendingMachine.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

namespace
{
	double TailChar_GetServerNow(const UWorld* World)
	{
		const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
		return GS ? GS->GetServerWorldTimeSeconds() : 0.0;
	}

	bool TailChar_HasFlag(uint8 Flags, ETailStatus Status)
	{
		return (Flags & static_cast<uint8>(Status)) != 0;
	}
}

// =====================================================================
// 생성, 초기화
// =====================================================================

ATailCharacter::ATailCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	FirstPersonArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(FirstPersonCamera);
	FirstPersonArms->SetOnlyOwnerSee(true);
	FirstPersonArms->CastShadow = false;
	FirstPersonArms->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 3인칭 몸: 남에게만 보임
	GetMesh()->SetOwnerNoSee(true);

	// 1인칭: 몸이 카메라 방향으로 회전
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;

	Stats = CreateDefaultSubobject<UTailStatsComponent>(TEXT("Stats"));
	Status = CreateDefaultSubobject<UTailStatusComponent>(TEXT("Status"));
}

void ATailCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps); // 빠지면 이동 복제가 깨진다
	DOREPLIFETIME_CONDITION(ATailCharacter, NextAttackServerTime, COND_OwnerOnly);
}

void ATailCharacter::BeginPlay()
{
	Super::BeginPlay();
	Status->OnStatusChanged.AddDynamic(this, &ATailCharacter::HandleStatusChanged);
}

void ATailCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController); // 서버에서만 호출됨

	Stats->AuthInitFromConfig(GetTailConfig());
	ApplyColorFromPlayerState();
}

void ATailCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState(); // 클라이언트에서 PlayerState 도착
	ApplyColorFromPlayerState();
}

const UTailGameConfig* ATailCharacter::GetTailConfig() const
{
	const ATailGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATailGameMode>() : nullptr;
	return GM ? GM->GetConfig() : nullptr;
}

// =====================================================================
// 공격
// =====================================================================

bool ATailCharacter::TryAttack(const FVector& AimDir)
{
	if (!HasAuthority() || !CanAct()) return false;

	UWorld* World = GetWorld();
	const double Now = TailChar_GetServerNow(World);
	if (Now < NextAttackServerTime) return false;

	// 1) 조준 검증: 클라이언트가 보낸 방향이 복제된 컨트롤 회전과 크게 다르면 서버 값 사용
	FVector Dir = AimDir.GetSafeNormal();
	const FVector ServerAim = GetAimDirection();
	if (Dir.IsNearlyZero() || FVector::DotProduct(Dir, ServerAim) < FMath::Cos(FMath::DegreesToRadians(MaxAimErrorDegrees)))
	{
		Dir = ServerAim;
	}

	// 2) 쿨타임 시작 (헛스윙도 쿨타임 소모)
	const UTailGameConfig* Config = GetTailConfig();
	const float Range = Stats->GetStat(ETailStat::AttackRange);
	const float Radius = Config ? Config->AttackRadius : 40.f;
	NextAttackServerTime = Now + Stats->GetStat(ETailStat::AttackCooldown);
	Multicast_PlayAttack();

	// 3) 카메라에서 구체 스윕
	const FVector Start = GetAimLocation();
	const FVector End = Start + Dir * Range;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TailAttack), false, this);
	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Radius), Params);

	// 4) 가장 가까운 살아있는 캐릭터 한 명
	for (const FHitResult& Hit : Hits)
	{
		ATailCharacter* Victim = Cast<ATailCharacter>(Hit.GetActor());
		const ATailPlayerState* VictimPS = Victim ? Victim->GetTailPlayerState() : nullptr;
		if (!Victim || Victim == this || !VictimPS || !VictimPS->IsAlive()) continue;

		if (ATailGameMode* GM = World->GetAuthGameMode<ATailGameMode>())
		{
			GM->ResolveCatch(this, Victim); // 시간 이동, 반격, Victim->AuthOnHit 호출은 GameMode가 담당
		}
		return true;
	}
	return false; // 헛스윙
}

float ATailCharacter::GetAttackCooldownRemaining() const
{
	return FMath::Max(0.f, static_cast<float>(NextAttackServerTime - TailChar_GetServerNow(GetWorld())));
}

void ATailCharacter::AuthOnHit(ATailCharacter* Attacker)
{
	if (!HasAuthority()) return;

	// 맞으면 하던 일 중단
	CancelVending();
	CancelItemCast();

	// 피격 가속 (데드 바이 데이라이트 참고). 이속 수정치는 HandleStatusChanged에서 붙이고 뗀다
	const UTailGameConfig* Config = GetTailConfig();
	Status->AuthAddStatus(ETailStatus::HitBoost, Config ? Config->HitBoostDuration : 2.f, Attacker);
}

// =====================================================================
// 자판기 (10초 채널링)
// =====================================================================

AVendingMachine* ATailCharacter::FindNearbyVendingMachine() const
{
	AVendingMachine* Best = nullptr;
	float BestDistSq = FMath::Square(VendingInteractRange);
	for (TActorIterator<AVendingMachine> It(GetWorld()); It; ++It)
	{
		if (!It->IsReady()) continue;
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = *It;
		}
	}
	return Best;
}

bool ATailCharacter::TryStartVending(AVendingMachine* Machine)
{
	if (!HasAuthority() || !Machine || !CanAct()) return false;

	ATailPlayerState* PS = GetTailPlayerState();
	const UTailGameConfig* Config = GetTailConfig();
	const float ChannelTime = Config ? Config->VendingChannelTime : 10.f;

	// 서버 검증: 빈 슬롯, 남은 시간이 채널링보다 길 것, 거리(렉 여유 20%)
	if (!PS || !PS->HasEmptySlot()) return false;
	if (PS->GetRemainingTime() <= ChannelTime) return false;
	if (FVector::Dist(Machine->GetActorLocation(), GetActorLocation()) > VendingInteractRange * 1.2f) return false;
	if (!Machine->AuthBeginUse(this)) return false; // 리필 중이거나 다른 사람이 사용 중

	ActiveVending = Machine;
	Status->AuthAddStatus(ETailStatus::Vending, ChannelTime, Machine);
	GetWorldTimerManager().SetTimer(VendingTimer, this, &ATailCharacter::OnVendingComplete, ChannelTime, false);
	return true;
}

void ATailCharacter::CancelVending()
{
	if (!HasAuthority() || !ActiveVending.IsValid()) return;

	GetWorldTimerManager().ClearTimer(VendingTimer);
	ActiveVending->AuthCancelUse(this);
	ActiveVending.Reset();
	Status->AuthRemoveStatus(ETailStatus::Vending); // 진행도를 저장하지 않으므로 다시 하면 처음부터
}

void ATailCharacter::OnVendingComplete()
{
	AVendingMachine* Machine = ActiveVending.Get();
	ActiveVending.Reset();
	Status->AuthRemoveStatus(ETailStatus::Vending);
	if (!Machine) return;

	UItemDefinition* Item = Machine->AuthCompleteUse(this);
	ATailPlayerState* PS = GetTailPlayerState();
	if (Item && PS)
	{
		PS->AuthAddItem(Item);
	}
}

// =====================================================================
// 아이템 (1, 2번 키)
// =====================================================================

bool ATailCharacter::TryUseItem(int32 SlotIndex, const FVector& AimDir, AActor* TargetActor)
{
	if (!HasAuthority() || !CanAct()) return false;

	ATailPlayerState* PS = GetTailPlayerState();
	const UItemDefinition* Def = PS ? PS->GetItemInSlot(SlotIndex) : nullptr;
	if (!Def || !Def->EffectClass) return false;

	// 즉시형
	if (Def->CastTime <= 0.f)
	{
		ExecuteItem(SlotIndex, AimDir, TargetActor);
		return true;
	}

	// 캐스팅형 (과자 봉지 2초 등): 끝날 때까지 아이템은 슬롯에 남겨 둔다
	PendingItemSlot = SlotIndex;
	PendingAimDir = AimDir;
	PendingTargetActor = TargetActor;
	Status->AuthAddStatus(ETailStatus::Casting, Def->CastTime, this);
	GetWorldTimerManager().SetTimer(ItemCastTimer, this, &ATailCharacter::OnItemCastComplete, Def->CastTime, false);
	return true;
}

void ATailCharacter::OnItemCastComplete()
{
	Status->AuthRemoveStatus(ETailStatus::Casting);
	const int32 Slot = PendingItemSlot;
	PendingItemSlot = INDEX_NONE;
	ExecuteItem(Slot, PendingAimDir, PendingTargetActor.Get());
}

void ATailCharacter::CancelItemCast()
{
	if (PendingItemSlot == INDEX_NONE) return;
	GetWorldTimerManager().ClearTimer(ItemCastTimer);
	PendingItemSlot = INDEX_NONE;
	Status->AuthRemoveStatus(ETailStatus::Casting);
}

void ATailCharacter::ExecuteItem(int32 SlotIndex, const FVector& AimDir, AActor* TargetActor)
{
	ATailPlayerState* PS = GetTailPlayerState();
	UItemDefinition* Def = PS ? PS->GetItemInSlot(SlotIndex) : nullptr;
	if (!Def || !Def->EffectClass) return;

	FItemContext Context;
	Context.User = this;
	Context.Definition = Def;
	Context.GameMode = GetWorld()->GetAuthGameMode<ATailGameMode>();
	Context.AimDirection = AimDir.IsNearlyZero() ? GetAimDirection() : AimDir.GetSafeNormal();
	Context.TargetActor = TargetActor;

	UItemEffect* Effect = NewObject<UItemEffect>(this, Def->EffectClass);
	if (!Effect->CanExecute(Context)) return; // 조건 불충족이면 아이템을 소모하지 않음

	PS->AuthRemoveItem(SlotIndex);
	Effect->Execute(Context);
}

// =====================================================================
// 상태
// =====================================================================

bool ATailCharacter::CanAct() const
{
	const ATailPlayerState* PS = GetTailPlayerState();
	if (!PS || !PS->IsAlive()) return false;
	return !IsStunned() && !IsCasting() && !IsVending();
}

bool ATailCharacter::IsStunned() const    { return Status && Status->HasStatus(ETailStatus::Stunned); }
bool ATailCharacter::IsCasting() const    { return Status && Status->HasStatus(ETailStatus::Casting); }
bool ATailCharacter::IsVending() const    { return Status && Status->HasStatus(ETailStatus::Vending); }
bool ATailCharacter::IsInvincible() const { return Status && Status->HasStatus(ETailStatus::Invincible); }
bool ATailCharacter::IsInvisible() const  { return Status && Status->HasStatus(ETailStatus::Invisible); }

void ATailCharacter::HandleStatusChanged(uint8 OldFlags, uint8 NewFlags)
{
	auto Added   = [OldFlags, NewFlags](ETailStatus S) { return !TailChar_HasFlag(OldFlags, S) && TailChar_HasFlag(NewFlags, S); };
	auto Removed = [OldFlags, NewFlags](ETailStatus S) { return TailChar_HasFlag(OldFlags, S) && !TailChar_HasFlag(NewFlags, S); };

	// --- 수치 (서버만) ---
	if (HasAuthority())
	{
		const UTailGameConfig* Config = GetTailConfig();

		if (Added(ETailStatus::HitBoost))
		{
			HitBoostModifierHandle = Stats->AuthAddModifier(ETailStat::MoveSpeed, 0.f, Config ? Config->HitBoostMultiplier : 1.5f);
		}
		if (Removed(ETailStatus::HitBoost) && HitBoostModifierHandle != 0)
		{
			Stats->AuthRemoveModifier(HitBoostModifierHandle);
			HitBoostModifierHandle = 0;
		}

		if (Added(ETailStatus::Fluid))
		{
			FluidModifierHandle = Stats->AuthAddModifier(ETailStat::MoveSpeed, 0.f, 1.1f); // 이속 +0.1
		}
		if (Removed(ETailStatus::Fluid) && FluidModifierHandle != 0)
		{
			Stats->AuthRemoveModifier(FluidModifierHandle);
			FluidModifierHandle = 0;
		}

		if (Added(ETailStatus::Stunned))
		{
			CancelVending();
			CancelItemCast();
		}
	}

	// --- 이동 잠금 (서버와 소유 클라이언트가 같아야 위치 보정이 안 생김) ---
	if (Added(ETailStatus::Stunned))
	{
		GetCharacterMovement()->DisableMovement();
	}
	if (Removed(ETailStatus::Stunned))
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}

	// --- 유체화: 다른 플레이어와 부딪히지 않음 ---
	if (Added(ETailStatus::Fluid))   GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	if (Removed(ETailStatus::Fluid)) GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	// --- 투명화: 남에게는 몸을 숨김. 본인은 원래 몸이 안 보이므로 영향 없음 ---
	if (Added(ETailStatus::Invisible) || Removed(ETailStatus::Invisible))
	{
		GetMesh()->SetVisibility(!TailChar_HasFlag(NewFlags, ETailStatus::Invisible), true);
		// TODO: 본인 화면 테두리 효과, 팔 머티리얼 반투명
	}

	// TODO: 스턴 이펙트, 무적 반짝임, 피격 가속 화면 효과
}

// =====================================================================
// 조준, 텔레포트, 연출
// =====================================================================

ATailPlayerState* ATailCharacter::GetTailPlayerState() const
{
	return GetPlayerState<ATailPlayerState>();
}

FVector ATailCharacter::GetAimLocation() const
{
	return FirstPersonCamera ? FirstPersonCamera->GetComponentLocation() : GetPawnViewLocation();
}

FVector ATailCharacter::GetAimDirection() const
{
	// 로컬은 컨트롤 회전, 서버/원격은 복제된 조준 각도를 사용
	return GetBaseAimRotation().Vector();
}

void ATailCharacter::AuthTeleportTo(const FVector& Location, const FRotator& Rotation)
{
	if (!HasAuthority()) return;
	CancelVending();
	CancelItemCast();
	TeleportTo(Location, Rotation, false, true);
	if (AController* C = GetController()) C->SetControlRotation(Rotation);
	Client_PlayTeleportFade();
}

void ATailCharacter::Client_PlayTeleportFade_Implementation()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->PlayerCameraManager)
	{
		// 검게 덮였다가 0.3초에 걸쳐 밝아짐 (1인칭 멀미 완화)
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.3f, FLinearColor::Black, false, false);
	}
}

void ATailCharacter::Multicast_PlayAttack_Implementation()
{
	// TODO: 1인칭 팔(본인), 3인칭 몸(타인)에 공격 몽타주 재생, 휘두르는 소리
}

void ATailCharacter::ApplyColorFromPlayerState()
{
	ATailPlayerState* PS = GetTailPlayerState();
	if (!PS) return;

	PS->OnColorChanged.RemoveDynamic(this, &ATailCharacter::HandleColorChanged);
	PS->OnColorChanged.AddDynamic(this, &ATailCharacter::HandleColorChanged);
	HandleColorChanged();
}

void ATailCharacter::HandleColorChanged()
{
	const ATailPlayerState* PS = GetTailPlayerState();
	if (!PS) return;

	// 머티리얼에 ColorParameterName 이름의 벡터 파라미터가 있어야 반영된다
	const FVector Color(PS->GetDisplayColor());
	GetMesh()->SetVectorParameterValueOnMaterials(ColorParameterName, Color);
	FirstPersonArms->SetVectorParameterValueOnMaterials(ColorParameterName, Color);
}

// =====================================================================
// RPC 입구 (플레이어 전용, 봇은 Try* 직접 호출)
// =====================================================================

void ATailCharacter::Server_Attack_Implementation(FVector_NetQuantizeNormal AimDir) { TryAttack(AimDir); }
void ATailCharacter::Server_UseItem_Implementation(int32 SlotIndex, FVector_NetQuantizeNormal AimDir, AActor* TargetActor) { TryUseItem(SlotIndex, AimDir, TargetActor); }
void ATailCharacter::Server_StartVending_Implementation(AVendingMachine* Machine) { TryStartVending(Machine); }
void ATailCharacter::Server_CancelVending_Implementation() { CancelVending(); }
