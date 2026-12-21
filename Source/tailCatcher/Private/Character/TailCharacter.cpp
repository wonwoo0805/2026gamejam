// TailCharacter.cpp - 캐릭터 기본 기능 구현
// 흐름 요약
//  - 공격:   Server_Attack -> TryAttack -> 스윕 -> GameMode::ResolveCatch -> (피격자) AuthOnHit
//  - 자판기: Server_StartVending -> TryStartVending -> 10초 타이머 -> OnVendingComplete -> 슬롯에 추가
//  - 아이템: Server_UseItem -> TryUseItem -> (캐스팅 타이머) -> ExecuteItem -> UItemEffect::TryExecute
//  - 상태:   StatusComponent 플래그 변경 -> HandleStatusChanged (서버/클라 모두에서 연출, 서버에서 수치)
#include "Character/TailCharacter.h"
#include "Audio/TailAudioSubsystem.h"
#include "Character/TailStatsComponent.h"
#include "Character/TailStatusComponent.h"
#include "Core/TailGameConfig.h"
#include "Game/TailGameMode.h"
#include "Game/TailGameState.h"
#include "TimerManager.h"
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

	// 1인칭 메시: 몸 메시 아래 (템플릿과 같은 구조)
	FirstPersonArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(GetMesh());
	FirstPersonArms->SetOnlyOwnerSee(true);
	FirstPersonArms->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonArms->CastShadow = false;
	FirstPersonArms->SetCollisionProfileName(FName("NoCollision"));

	// 카메라: 1인칭 메시의 head 소켓
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(FirstPersonArms, FName("head"));
	FirstPersonCamera->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.f), FRotator(0.f, 90.f, 0.f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->bEnableFirstPersonFieldOfView = true;
	FirstPersonCamera->bEnableFirstPersonScale = true;
	FirstPersonCamera->FirstPersonFieldOfView = 70.f;
	FirstPersonCamera->FirstPersonScale = 0.6f;

	// 3인칭 몸: 남에게만 보임
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	// 1인칭: 몸이 카메라 방향으로 회전
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;

	Stats = CreateDefaultSubobject<UTailStatsComponent>(TEXT("Stats"));
	Status = CreateDefaultSubobject<UTailStatusComponent>(TEXT("Status"));
}

void ATailCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps); // 빠지면 이동 복제가 깨진다
	DOREPLIFETIME(ATailCharacter, bPenaltyPassThrough);
	DOREPLIFETIME_CONDITION(ATailCharacter, NextAttackServerTime, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATailCharacter, VendingEndTime, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATailCharacter, VendingDuration, COND_OwnerOnly);
}

void ATailCharacter::BeginPlay()
{
	Super::BeginPlay();
	Status->OnStatusChanged.AddUniqueDynamic(this, &ATailCharacter::HandleStatusChanged);
	ApplyColorFromPlayerState();
	if (Status->GetStatusFlags()) HandleStatusChanged(0, Status->GetStatusFlags());
}

void ATailCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && ActiveVending.IsValid()) ActiveVending->AuthCancelUse(this);
	if (RevealedTarget.IsValid()) RevealTarget(nullptr, 0.f);
	Super::EndPlay(EndPlayReason);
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
	if (Dir.ContainsNaN() || Dir.IsNearlyZero() || (IsPlayerControlled() && FVector::DotProduct(Dir, ServerAim) < FMath::Cos(FMath::DegreesToRadians(MaxAimErrorDegrees))))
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

void ATailCharacter::AuthOnHit(ATailCharacter* Attacker, bool bCorrectTarget)
{
	if (!HasAuthority()) return;

	// 맞으면 하던 일 중단
	CancelVending();
	CancelItemCast();

	const UTailGameConfig* Config = GetTailConfig();
	const float Duration = Config ? Config->HitBoostDuration : 2.f;
	if (Duration <= 0.f) return;
	if (bCorrectTarget)
	{
		Status->AuthAddStatus(ETailStatus::HitBoost, Duration, Attacker);
		return;
	}

	// 오타격은 기존 피격 가속을 연장하지 않고 통과 시간만 갱신한다.
	bPenaltyPassThrough = true;
	UpdatePawnCollision();
	GetWorldTimerManager().SetTimer(PenaltyPassThroughTimer, this, &ATailCharacter::EndPenaltyPassThrough, Duration, false);
}

void ATailCharacter::EndPenaltyPassThrough()
{
	bPenaltyPassThrough = false;
	UpdatePawnCollision();
}

void ATailCharacter::UpdatePawnCollision()
{
	const bool bPassThrough = bPenaltyPassThrough || Status->HasStatus(ETailStatus::Fluid) || Status->HasStatus(ETailStatus::HitBoost);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bPassThrough ? ECR_Overlap : ECR_Block);
}

// =====================================================================
// 자판기 (10초 채널링)
// =====================================================================

AVendingMachine* ATailCharacter::FindNearbyVendingMachine(float MaxDistance) const
{
	AVendingMachine* Best = nullptr;
	double BestDistSq = FMath::Square(MaxDistance < 0.f ? double(VendingInteractRange) : double(MaxDistance));
	for (TActorIterator<AVendingMachine> It(GetWorld()); It; ++It)
	{
		if (!It->IsReady()) continue;
		const double DistSq = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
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
	if (!HasAuthority() || !IsValid(Machine) || !CanAct()) return false;

	ATailPlayerState* PS = GetTailPlayerState();
	const UTailGameConfig* Config = GetTailConfig();
	const float ChannelTime = Config ? Config->VendingChannelTime : 10.f;

	// 서버 검증: 빈 슬롯, 남은 시간이 채널링보다 길 것, 거리(렉 여유 20%)
	if (!PS || !PS->HasEmptySlot()) return false;
	if (PS->GetRemainingTime() <= ChannelTime) return false;
	if (FVector::Dist(Machine->GetActorLocation(), GetActorLocation()) > VendingInteractRange * 1.2f) return false;
	if (!Machine->AuthBeginUse(this)) return false; // 리필 중이거나 다른 사람이 사용 중

	ActiveVending = Machine;
	// 타이머와 상태 만료가 같은 프레임에 경쟁하지 않게 완료/취소 시 직접 해제한다.
	VendingDuration = ChannelTime;
	VendingEndTime = TailChar_GetServerNow(GetWorld()) + ChannelTime;
	Status->AuthAddStatus(ETailStatus::Vending, 0.f, Machine);
	if (ChannelTime <= 0.f) OnVendingComplete();
	else GetWorldTimerManager().SetTimer(VendingTimer, this, &ATailCharacter::OnVendingComplete, ChannelTime, false);
	return true;
}

void ATailCharacter::CancelVending()
{
	if (!HasAuthority() || !IsVending()) return;
	GetWorldTimerManager().ClearTimer(VendingTimer);
	if (ActiveVending.IsValid()) ActiveVending->AuthCancelUse(this);
	ActiveVending.Reset();
	VendingEndTime = 0.;
	Status->AuthRemoveStatus(ETailStatus::Vending);
}

void ATailCharacter::OnVendingComplete()
{
	ATailPlayerState* PS = GetTailPlayerState();
	if (ActiveVending.IsValid() && GetDistanceTo(ActiveVending.Get()) <= VendingInteractRange * 1.2f && PS && PS->IsAlive() && PS->GetRemainingTime() > 0.f
		&& GetWorld()->GetGameState<ATailGameState>()->GetMatchPhase() == ETailMatchPhase::InProgress)
	{
		PS->AuthAddItem(ActiveVending->AuthCompleteUse(this));
	}
	CancelVending();
}

float ATailCharacter::GetVendingProgress() const
{
	const AGameStateBase* GS = GetWorld()->GetGameState();
	if (!IsVending() || !GS || VendingDuration <= 0.f) return 0.f;
	return FMath::Clamp(1.f - float(VendingEndTime - GS->GetServerWorldTimeSeconds()) / VendingDuration, 0.f, 1.f);
}

// =====================================================================
// 아이템 (1, 2번 키)
// =====================================================================

bool ATailCharacter::TryUseItem(int32 SlotIndex, const FVector& AimDir, AActor* TargetActor)
{
	if (!HasAuthority() || !CanAct()) return false;

	ATailPlayerState* PS = GetTailPlayerState();
	const UItemDefinition* Def = PS ? PS->GetItemInSlot(SlotIndex) : nullptr;
	if (!Def || !Def->EffectClass || Def->EffectClass->HasAnyClassFlags(CLASS_Abstract)) return false;
	if (Def->Targeting != EItemTargeting::Self)
	{
		if (AimDir.ContainsNaN() || AimDir.IsNearlyZero()) return false;
		if (IsPlayerControlled() && FVector::DotProduct(AimDir.GetSafeNormal(), GetAimDirection()) < FMath::Cos(FMath::DegreesToRadians(MaxAimErrorDegrees))) return false;
	}

	// 즉시형
	if (Def->CastTime <= 0.f)
	{
		return ExecuteItem(SlotIndex, AimDir, TargetActor);
	}

	// 캐스팅형 (과자 봉지 2초 등): 끝날 때까지 아이템은 슬롯에 남겨 둔다
	PendingItemSlot = SlotIndex;
	PendingAimDir = AimDir;
	PendingTargetActor = TargetActor;
	Status->AuthAddStatus(ETailStatus::Casting, 0.f, this);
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

ATailCharacter* ATailCharacter::TraceAimCharacter(const FVector& Direction, float Range) const
{
	if (Range <= 0.f || Direction.ContainsNaN()) return nullptr;
	const FVector Start = GetAimLocation();
	FHitResult Hit;
	GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Direction.GetSafeNormal() * Range,
		ECC_Camera, FCollisionQueryParams(SCENE_QUERY_STAT(TailAim), false, this));
	return Cast<ATailCharacter>(Hit.GetActor());
}

bool ATailCharacter::ExecuteItem(int32 SlotIndex, const FVector& AimDir, AActor* TargetActor)
{
	ATailPlayerState* PS = GetTailPlayerState();
	UItemDefinition* Def = PS ? PS->GetItemInSlot(SlotIndex) : nullptr;
	if (!CanAct() || !Def || !Def->EffectClass || Def->EffectClass->HasAnyClassFlags(CLASS_Abstract)) return false;

	FItemContext Context;
	Context.User = this;
	Context.Definition = Def;
	Context.GameMode = GetWorld()->GetAuthGameMode<ATailGameMode>();
	Context.AimDirection = AimDir.IsNearlyZero() ? GetAimDirection() : AimDir.GetSafeNormal();
	if (Def->Targeting == EItemTargeting::AimActor)
	{
		// 클라이언트가 보낸 대상이 실제로 사거리 안에서 조준선에 맞았는지 서버에서 다시 확인한다.
		if (!IsValid(TargetActor) || TraceAimCharacter(Context.AimDirection, Def->Range) != TargetActor) return false;
		Context.TargetActor = TargetActor;
	}

	UItemEffect* Effect = NewObject<UItemEffect>(this, Def->EffectClass);
	if (!Context.GameMode || !Effect->TryExecute(Context)) return false;
	if (IsValid(PS) && PS->GetItemInSlot(SlotIndex) == Def) PS->AuthRemoveItem(SlotIndex);
	if (!IsActorBeingDestroyed()) Multicast_PlayItem(Def);
	return true;
}

// =====================================================================
// 상태
// =====================================================================

bool ATailCharacter::CanAct() const
{
	const ATailPlayerState* PS = GetTailPlayerState();
	const ATailGameState* GS = GetWorld()->GetGameState<ATailGameState>();
	if (!GS || GS->GetMatchPhase() != ETailMatchPhase::InProgress || !PS || !PS->IsAlive() || PS->GetRemainingTime() <= 0.f) return false;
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
	if (Added(ETailStatus::Stunned) || Removed(ETailStatus::Stunned) || Added(ETailStatus::Vending) || Removed(ETailStatus::Vending))
	{
		if (IsStunned() || IsVending()) GetCharacterMovement()->DisableMovement();
		else GetCharacterMovement()->SetDefaultMovementMode();
	}

	// --- 유체화 & 피격 가속: 좁은 문 길막 방지용 플레이어 통과 ---
	if (Added(ETailStatus::Fluid) || Removed(ETailStatus::Fluid) || Added(ETailStatus::HitBoost) || Removed(ETailStatus::HitBoost))
	{
		UpdatePawnCollision();
	}

	// --- 투명화: 남에게는 몸을 숨김. 본인은 원래 몸이 안 보이므로 영향 없음 ---
	if (Added(ETailStatus::Invisible) || Removed(ETailStatus::Invisible))
	{
		GetMesh()->SetVisibility(!TailChar_HasFlag(NewFlags, ETailStatus::Invisible), true);
		FirstPersonArms->SetScalarParameterValueOnMaterials(TEXT("Opacity"), IsInvisible() ? 0.35f : 1.f);
		if (Removed(ETailStatus::Invisible))
		{
			if (auto* Audio = UTailAudioSubsystem::Get(GetWorld())) Audio->PlayBuffEnd(ETailItem::Invisible, GetActorLocation());
		}
	}

	OnStatusChanged.Broadcast(OldFlags, Status->GetStatusFlags());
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

bool ATailCharacter::AuthTeleportTo(const FVector& Location, const FRotator& Rotation)
{
	if (!HasAuthority() || !TeleportTo(Location, Rotation)) return false;
	CancelVending();
	CancelItemCast();
	GetCharacterMovement()->StopMovementImmediately();
	if (AController* C = GetController()) C->SetControlRotation(Rotation);
	if (IsPlayerControlled()) Client_PlayTeleportFade();
	return true;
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

void ATailCharacter::PlayLocalAttack()
{
	if (auto* Audio = UTailAudioSubsystem::Get(GetWorld())) Audio->PlaySwing(GetActorLocation());
	OnAttackPlayed();
}

void ATailCharacter::Multicast_PlayAttack_Implementation()
{
	// 입력한 플레이어는 이미 로컬에서 재생했다. 봇과 다른 플레이어의 공격만 표시한다.
	if (!IsLocallyControlled() || !IsPlayerControlled()) PlayLocalAttack();
}

void ATailCharacter::Multicast_PlayItem_Implementation(UItemDefinition* Item)
{
	if (Item)
	{
		if (auto* Audio = UTailAudioSubsystem::Get(GetWorld())) Audio->PlayItem(Item->Kind, GetActorLocation());
	}
	OnItemPlayed(Item);
}

void ATailCharacter::Client_RevealTarget_Implementation(ATailPlayerState* TargetPlayer, float Duration)
{
	RevealTarget(TargetPlayer, Duration);
}

void ATailCharacter::RevealTarget(ATailPlayerState* TargetPlayer, float Duration)
{
	if (RevealedTarget.IsValid())
	{
		if (ATailCharacter* Previous = Cast<ATailCharacter>(RevealedTarget->GetPawn())) Previous->GetMesh()->SetRenderCustomDepth(false);
	}
	RevealedTarget = TargetPlayer;
	if (TargetPlayer)
	{
		if (ATailCharacter* Target = Cast<ATailCharacter>(TargetPlayer->GetPawn())) Target->GetMesh()->SetRenderCustomDepth(true);
		GetWorldTimerManager().SetTimer(RevealTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { RevealTarget(nullptr, 0.f); }), Duration, false);
	}
	OnTargetRevealed(TargetPlayer, Duration);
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
