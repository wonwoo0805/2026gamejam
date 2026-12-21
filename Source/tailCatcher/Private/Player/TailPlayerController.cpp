#include "Player/TailPlayerController.h"
#include "Character/TailCharacter.h"
#include "World/VendingMachine.h"
#include "Game/TailGameMode.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"

ATailPlayerController::ATailPlayerController() {}

void ATailPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController() || !DefaultMappingContext) return;
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void ATailPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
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

ATailCharacter* ATailPlayerController::GetTailCharacter() const
{
	return Cast<ATailCharacter>(GetPawn());
}

void ATailPlayerController::HandleMove(const FInputActionValue& Value)
{
	ATailCharacter* C = GetTailCharacter();
	if (!C) return;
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
	if (ATailCharacter* C = GetTailCharacter())
	{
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
	if (ATailCharacter* C = GetTailCharacter())
	{
		C->Server_UseItem(SlotIndex, C->GetAimDirection(), TraceAimActor(3000.f));
	}
}

AActor* ATailPlayerController::TraceAimActor(float MaxDistance) const
{
	// TODO: 카메라에서 라인 트레이스, ATailCharacter면 반환
	return nullptr;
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
