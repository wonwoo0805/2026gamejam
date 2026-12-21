#include "UI/TailHUD.h"
#include "Character/TailCharacter.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "Game/TailGameState.h"
#include "Items/ItemDefinition.h"
#include "Player/TailPlayerState.h"
#include "World/VendingMachine.h"

void ATailHUD::DrawHUD()
{
	Super::DrawHUD();
	const ATailGameState* GS = GetWorld()->GetGameState<ATailGameState>();
	const ATailPlayerState* PS = PlayerOwner->GetPlayerState<ATailPlayerState>();
	if (!GS || !PS || !Canvas) return;
	const float X = Canvas->ClipX * 0.5f;
	const float Y = Canvas->ClipY * 0.5f;
	const FLinearColor Panel(0.01f, 0.02f, 0.04f, 0.8f);
	const FLinearColor White = FLinearColor::White;
	DrawRect(Panel, 20, 20, 245, 78);
	DrawRect(PS->GetTrueColor(), 32, 32, 20, 20);
	DrawText(FString::Printf(TEXT("YOU  #%d     %.1f s"), PS->GetTailNumber() + 1, PS->GetRemainingTime()), White, 62, 32, nullptr, 1.3f);
	if (ATailPlayerState* Target = PS->GetTargetPlayerState())
	{
		DrawRect(Target->GetTrueColor(), 32, 64, 20, 20);
		DrawText(TEXT("TARGET"), White, 62, 64, nullptr, 1.3f);
	}

	if (GS->GetMatchPhase() == ETailMatchPhase::Lobby)
	{
		DrawText(PlayerOwner->HasAuthority() ? TEXT("[ENTER] Start match") : TEXT("Waiting for host"), White, X - 115, Y, nullptr, 1.6f);
		return;
	}
	if (GS->GetMatchPhase() == ETailMatchPhase::Countdown)
	{
		DrawText(FString::FromInt(FMath::CeilToInt(GS->GetPhaseTimeRemaining())), White, X - 12, Y - 40, nullptr, 4.f);
		return;
	}
	if (GS->GetMatchPhase() == ETailMatchPhase::Ended)
	{
		DrawRect(Panel, X - 130, Y - 155, 260, 310);
		DrawText(GS->Rankings.IsEmpty() ? TEXT("DRAW") : TEXT("RESULTS"), White, X - 60, Y - 140, nullptr, 1.8f);
		for (int32 i = 0; i < GS->Rankings.Num(); ++i)
		{
			DrawText(FString::Printf(TEXT("%d.   Player #%d"), i + 1, GS->Rankings[i] + 1), White, X - 85, Y - 95 + i * 28, nullptr, 1.3f);
		}
		return;
	}
	const ATailCharacter* User = Cast<ATailCharacter>(PlayerOwner->GetPawn());
	if (!User || !PS->IsAlive())
	{
		DrawText(TEXT("[SPACE] Next player"), White, X - 100, Canvas->ClipY - 60, nullptr, 1.3f);
		return;
	}
	const FLinearColor Cross = User->GetAttackCooldownRemaining() > 0 ? FLinearColor::Gray : White;
	DrawRect(Cross, X - 7, Y - 1, 14, 2);
	DrawRect(Cross, X - 1, Y - 7, 2, 14);
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		const UItemDefinition* Item = PS->GetItemInSlot(Slot);
		const float Left = X - 170 + Slot * 174;
		DrawRect(Panel, Left, Canvas->ClipY - 72, 166, 48);
		DrawText(FString::Printf(TEXT("[%d] %s"), Slot + 1, Item ? *Item->DisplayName.ToString() : TEXT("-")),
			White, Left + 12, Canvas->ClipY - 58, nullptr, 1.25f);
	}
	if (User->IsVending())
	{
		DrawRect(Panel, X - 100, Y + 50, 200, 10);
		DrawRect(White, X - 100, Y + 50, 200 * User->GetVendingProgress(), 10);
	}
	if (User->IsStunned() || User->IsCasting())
	{
		DrawText(User->IsStunned() ? TEXT("STUNNED") : TEXT("CASTING"), White, X - 40, Y + 70);
	}

	for (APlayerState* Other : GS->PlayerArray)
	{
		const ATailPlayerState* Tail = Cast<ATailPlayerState>(Other);
		const ATailCharacter* Body = Tail ? Cast<ATailCharacter>(Tail->GetPawn()) : nullptr;
		if (!Body || Body == User || !Tail->IsAlive()) continue;
		const bool bReveal = Tail == User->GetRevealedTarget();
		if (!bReveal && (Body->IsInvisible() || !PlayerOwner->LineOfSightTo(Body))) continue;
		FVector2D Screen;
		if (PlayerOwner->ProjectWorldLocationToScreen(Body->GetActorLocation() + FVector(0,0,112), Screen, true))
		{
			DrawRect(Panel, Screen.X - 12, Screen.Y - 12, 24, 24);
			DrawRect(Tail->GetDisplayColor(), Screen.X - 9, Screen.Y - 9, 18, 18);
			if (bReveal) DrawText(TEXT("TARGET"), White, Screen.X - 25, Screen.Y - 32);
		}
		if (bReveal)
		{
			const float Angle = FMath::DegreesToRadians((Body->GetActorLocation() - User->GetActorLocation()).Rotation().Yaw - PlayerOwner->GetControlRotation().Yaw);
			DrawLine(X, Y - 100, X + 32 * FMath::Sin(Angle), Y - 100 - 32 * FMath::Cos(Angle), Tail->GetTrueColor(), 5.f);
		}
	}
	for (TActorIterator<AVendingMachine> It(GetWorld()); It; ++It)
	{
		if (User->GetDistanceTo(*It) > 800.f || !PlayerOwner->LineOfSightTo(*It)) continue;
		FVector2D Screen;
		if (!PlayerOwner->ProjectWorldLocationToScreen(It->GetActorLocation() + FVector(0,0,110), Screen, true)) continue;
		DrawRect(Panel, Screen.X - 40, Screen.Y, 80, 6);
		DrawRect(White, Screen.X - 40, Screen.Y, 80 * It->GetRefillProgress(), 6);
		DrawText(It->IsInUse() ? TEXT("BUSY") : It->IsReady() ? TEXT("[F] ITEM") : TEXT("REFILL"), White, Screen.X - 25, Screen.Y - 20);
	}
}
