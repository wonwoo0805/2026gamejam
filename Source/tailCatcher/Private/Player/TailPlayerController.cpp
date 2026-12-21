#include "Player/TailPlayerController.h"
#include "Character/TailCharacter.h"
#include "World/VendingMachine.h"
#include "Game/TailGameMode.h"
#include "Game/TailGameState.h"
#include "Player/TailPlayerState.h"
#include "Items/ItemDefinition.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"

ATailPlayerController::ATailPlayerController()
{
	bShowMouseCursor = false;
}

void ATailPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController() || !DefaultMappingContext) return;
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
		// IMC_Default의 IA_Look은 게임패드만 연결돼 있을 수 있다.
		DefaultMappingContext->ForEachKeyMapping([this](const FEnhancedActionKeyMapping& Mapping)
		{
			if (LookAction && Mapping.Action.Get() == LookAction.Get() &&
				(Mapping.Key == EKeys::Mouse2D || Mapping.Key == EKeys::MouseX || Mapping.Key == EKeys::MouseY))
			{
				bMouseLookMapped = true;
			}
		});
	}
}

void ATailPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ThisClass::StartMatch);
	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ThisClass::CycleSpectator).bConsumeInput = false;

	
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EIC) return;
	if (MoveAction)     EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATailPlayerController::HandleMove);
	if (LookAction)     EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ATailPlayerController::HandleLook);
	if (AttackAction)   EIC->BindAction(AttackAction, ETriggerEvent::Started, this, &ATailPlayerController::HandleAttack);
	if (Item1Action)    EIC->BindAction(Item1Action, ETriggerEvent::Started, this, &ATailPlayerController::HandleItem1);
	if (Item2Action)    EIC->BindAction(Item2Action, ETriggerEvent::Started, this, &ATailPlayerController::HandleItem2);
	if (InteractAction) EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ATailPlayerController::HandleInteract);
	if (DebugStartAction) EIC->BindAction(DebugStartAction, ETriggerEvent::Started, this, &ATailPlayerController::HandleDebugStart);
}

void ATailPlayerController::StartMatch()
{
	if (IsLocalController() && HasAuthority()) Server_RequestStartMatch();
}

void ATailPlayerController::CycleSpectator()
{
	const ATailPlayerState* PS = GetPlayerState<ATailPlayerState>();
	const ATailGameState* GS = GetWorld()->GetGameState<ATailGameState>();
	if (!PS || PS->IsAlive() || !GS) return;
	TArray<APawn*> Alive;
	for (APlayerState* Other : GS->PlayerArray)
	{
		const ATailPlayerState* Tail = Cast<ATailPlayerState>(Other);
		if (Tail && Tail->IsAlive() && Tail->GetPawn()) Alive.Add(Tail->GetPawn());
	}
	if (Alive.IsEmpty()) return;
	const int32 Index = Alive.IndexOfByKey(Cast<APawn>(GetViewTarget()));
	SetViewTarget(Alive[(Index + 1) % Alive.Num()]);
}

void ATailPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!IsLocalController()) return;
	ATailCharacter* TailPawn = GetTailCharacter();
	if (!TailPawn)
	{
		if (!Cast<ATailCharacter>(GetViewTarget())) CycleSpectator();
		return;
	}

	// 블루프린트에 지정한 입력 액션이 없는 경우에만 기본 키를 읽는다.
	if (!MoveAction)
	{
		const FVector2D Axis(int32(IsInputKeyDown(EKeys::D)) - int32(IsInputKeyDown(EKeys::A)),
			int32(IsInputKeyDown(EKeys::W)) - int32(IsInputKeyDown(EKeys::S)));
		if (!Axis.IsNearlyZero()) HandleMove(FInputActionValue(Axis));
	}
	if (!bMouseLookMapped)
	{
		float X, Y;
		GetInputMouseDelta(X, Y);
		HandleLook(FInputActionValue(FVector2D(X, -Y)));
	}
	if (!AttackAction && WasInputKeyJustPressed(EKeys::LeftMouseButton)) HandleAttack(FInputActionValue(true));
	if (!Item1Action && WasInputKeyJustPressed(EKeys::One)) UseItemSlot(0);
	if (!Item2Action && WasInputKeyJustPressed(EKeys::Two)) UseItemSlot(1);
	if (!InteractAction && WasInputKeyJustPressed(EKeys::F)) HandleInteract(FInputActionValue(true));
}

ATailCharacter* ATailPlayerController::GetTailCharacter() const
{
	return Cast<ATailCharacter>(GetPawn());
}

void ATailPlayerController::HandleMove(const FInputActionValue& Value)
{
	ATailCharacter* C = GetTailCharacter();
	const ATailGameState* GS = GetWorld()->GetGameState<ATailGameState>();
	if (!C || !GS || GS->GetMatchPhase() != ETailMatchPhase::InProgress || C->IsStunned()) return;
	if (C->IsVending()) { C->Server_CancelVending(); return; }
	const FVector2D Axis = Value.Get<FVector2D>();
	C->AddMovementInput(C->GetActorForwardVector(), Axis.Y);
	C->AddMovementInput(C->GetActorRightVector(), Axis.X);
}

void ATailPlayerController::HandleLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddYawInput(Axis.X);
	AddPitchInput(Axis.Y);
}

void ATailPlayerController::HandleAttack(const FInputActionValue& Value)
{
	if (ATailCharacter* C = GetTailCharacter(); C && C->CanAct() && C->GetAttackCooldownRemaining() <= 0.f)
	{
		C->PlayLocalAttack();
		C->Server_Attack(C->GetAimDirection());
	}
}

void ATailPlayerController::HandleItem1(const FInputActionValue& Value) { UseItemSlot(0); }
void ATailPlayerController::HandleItem2(const FInputActionValue& Value) { UseItemSlot(1); }

void ATailPlayerController::HandleInteract(const FInputActionValue& Value)
{
	ATailCharacter* C = GetTailCharacter();
	if (!C) return;
	if (C->IsVending()) { C->Server_CancelVending(); return; }
	if (AVendingMachine* Machine = C->FindNearbyVendingMachine())
	{
		C->Server_StartVending(Machine);
	}
}

void ATailPlayerController::UseItemSlot(int32 SlotIndex)
{
	ATailCharacter* TailPawn = GetTailCharacter();
	if (!TailPawn || !TailPawn->CanAct()) return;
	const UItemDefinition* Item = TailPawn->GetTailPlayerState()->GetItemInSlot(SlotIndex);
	if (!Item) return;
	AActor* Target = Item->Targeting == EItemTargeting::AimActor ? TraceAimActor(Item->Range) : nullptr;
	TailPawn->Server_UseItem(SlotIndex, TailPawn->GetAimDirection(), Target);
}

AActor* ATailPlayerController::TraceAimActor(float MaxDistance) const
{
	const ATailCharacter* C = GetTailCharacter();
	return C ? C->TraceAimCharacter(C->GetAimDirection(), MaxDistance) : nullptr;
}

void ATailPlayerController::HandleDebugStart(const FInputActionValue& Value)
{
	Server_RequestStartMatch();
}

void ATailPlayerController::Server_RequestStartMatch_Implementation()
{
	// 서버에서 IsLocalController()가 true인 PC = 리슨 서버 호스트
	if (!IsLocalController()) return;
	if (ATailGameMode* GM = GetWorld()->GetAuthGameMode<ATailGameMode>())
	{
		GM->StartTailMatch();
	}
}
