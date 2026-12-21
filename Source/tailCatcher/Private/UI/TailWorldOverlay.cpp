#include "TailMatchOverlay.h"

#include "TailHudPaint.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Character/TailCharacter.h"
#include "Character/TailStatsComponent.h"
#include "Core/TailGameConfig.h"
#include "EngineUtils.h"
#include "Game/TailGameState.h"
#include "GameFramework/PlayerController.h"
#include "Player/TailPlayerState.h"
#include "World/VendingMachine.h"

namespace TailUI
{
	static bool Project(const FPaint& P, const APlayerController* PC, const FVector& Location, FVector2D& Screen)
	{
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Location, Screen, true)) return false;
		Screen /= P.GetScale();
		return Screen.X >= 0 && Screen.X <= P.Width && Screen.Y >= 0 && Screen.Y <= P.Height;
	}

	// Preview the same sweep used by TryAttack, without telling the server to attack.
	static bool InReach(const ATailCharacter& User, float Range, float Radius)
	{
		const FVector Start = User.GetAimLocation();
		TArray<FHitResult> Hits;
		User.GetWorld()->SweepMultiByChannel(Hits, Start, Start + Range * User.GetAimDirection(), FQuat::Identity,
			ECC_Pawn, FCollisionShape::MakeSphere(Radius), FCollisionQueryParams(SCENE_QUERY_STAT(TailHudAim), false, &User));
		for (const FHitResult& Hit : Hits)
		{
			const ATailCharacter* Body = Cast<ATailCharacter>(Hit.GetActor());
			const ATailPlayerState* Other = Body ? Body->GetTailPlayerState() : nullptr;
			if (!Other || !Other->IsAlive()) continue;
			return !Body->IsInvincible() && (!Body->IsInvisible() || Other == User.GetRevealedTarget());
		}
		return false;
	}

	static void Crosshair(FPaint& P, const ATailCharacter& User, const UTailGameConfig& Config)
	{
		const float X = P.Width / 2, Y = P.Height / 2;
		const float Wait = User.GetAttackCooldownRemaining();
		const bool bReady = User.CanAct() && Wait <= 0.f;
		P.Image("Crosshair", X - 25, Y - 25, 50, 50, bReady ? FLinearColor::White : Sage);
		const UTailStatsComponent* Stats = User.GetStats();
		if (Wait > 0.f)
		{
			const float Duration = Stats->GetStat(ETailStat::AttackCooldown);
			P.Arc(X, Y, 32, 1, Ink, 6);
			P.Arc(X, Y, 32, Wait / FMath::Max(Wait, Duration), Gold, 4);
			P.Image("Hint", X - 27, Y + 40, 54, 26);
			P.Text(FString::Printf(TEXT("%.1f"), Wait), X, Y + 53, 13, Cream, 43);
		}
		else if (bReady && InReach(User, Stats->GetStat(ETailStat::AttackRange), Config.AttackRadius))
		{
			P.Image("Brackets", X - 40, Y - 40, 80, 80);
		}
	}

	static void Vending(FPaint& P, const ATailCharacter& User, const ATailPlayerState& Player,
		const UTailGameConfig& Config, const APlayerController* PC)
	{
		const float X = P.Width / 2;
		const float Y = P.Height * .69f;
		const AVendingMachine* Nearby = User.CanAct() ? User.FindNearbyVendingMachine() : nullptr;
		if (User.IsVending())
		{
			const float Progress = User.GetVendingProgress();
			P.Image("Drawing", X - 177.5f, Y, 355, 111);
			P.Image("DrawFill", X - 152, Y + 68, 302 * Progress, 12);
			P.Text(FString::Printf(TEXT("%d%%"), FMath::FloorToInt(100 * Progress)), X + 2, Y + 34, 20, Gold, 92);
		}
		else if (Nearby)
		{
			P.Image("Prompt", X - 149, Y, 297, 78);
			if (!Player.HasEmptySlot() || Player.GetRemainingTime() <= Config.VendingChannelTime)
			{
				P.Text(Player.HasEmptySlot() ? TEXT("남은 시간이 부족합니다") : TEXT("아이템 칸이 가득 찼습니다"),
					X, Y + 38, 16, Coral, 260);
			}
			else
			{
				P.Image("KeyF", X - 132, Y + 17, 44, 44);
				P.Image("DrawItem", X - 70, Y + 27, 101, 23);
				P.Text(FString::Printf(TEXT("%g초"), Config.VendingChannelTime), X + 90, Y + 38, 19, Gold, 77);
			}
		}

		for (TActorIterator<AVendingMachine> It(User.GetWorld()); It; ++It)
		{
			if (*It == Nearby || User.GetDistanceTo(*It) > 800.f || !PC->LineOfSightTo(*It)) continue;
			FVector2D Screen;
			if (!Project(P, PC, It->GetActorLocation() + FVector(0, 0, 110), Screen)) continue;
			const float SX = Screen.X, SY = Screen.Y;
			if (!It->IsReady() && !It->IsInUse())
			{
				const float Progress = It->GetRefillProgress();
				P.Image("Refill", SX - 103.6f, SY, 207.2f, 71.2f);
				P.Image("RefillFill", SX - 84, SY + 44, 168 * Progress, 9.6f);
				P.Text(FString::Printf(TEXT("%d%%"), FMath::FloorToInt(Progress * 100)), SX + 50, SY + 26, 15, Mint, 70);
			}
			else if (!User.IsVending())
			{
				P.Image("Hint", SX - 58, SY, 116, 33);
				P.Text(It->IsInUse() ? TEXT("사용 중") : TEXT("자판기"), SX, SY + 16, 13, Cream, 94);
			}
		}
	}
}

void UTailMatchOverlay::DrawWorld(TailUI::FPaint& P, const ATailGameState& Game, const ATailCharacter& User,
	const ATailPlayerState& Player, const UTailGameConfig& Config) const
{
	using namespace TailUI;
	APlayerController* PC = GetOwningPlayer();
	for (APlayerState* Base : Game.PlayerArray)
	{
		const ATailPlayerState* Other = Cast<ATailPlayerState>(Base);
		const ATailCharacter* Body = Other ? Cast<ATailCharacter>(Other->GetPawn()) : nullptr;
		if (!Body || Body == &User || !Other->IsAlive()) continue;
		const bool bReveal = Other == User.GetRevealedTarget();
		if (!bReveal && (Body->IsInvisible() || !PC->LineOfSightTo(Body))) continue;
		FVector2D Screen;
		if (Project(P, PC, Body->GetActorLocation() + FVector(0, 0, 112), Screen))
		{
			const bool bDisguised = !Other->GetDisplayColor().Equals(Other->GetTrueColor());
			P.Image("Badge", Screen.X - 20, Screen.Y - 19, 40, 38, Ink);
			if (bDisguised) P.Image("Badge", Screen.X - 17, Screen.Y - 16, 34, 32, Other->GetDisplayColor());
			else P.Badge(Screen.X - 17, Screen.Y - 16, 34, Other->GetTailNumber(), Other->GetDisplayColor());
			if (bReveal) P.Image("Aim", Screen.X - 14, Screen.Y - 51, 28, 28, Gold);
		}
		if (bReveal)
		{
			const float Angle = (Body->GetActorLocation() - User.GetActorLocation()).Rotation().Yaw - PC->GetControlRotation().Yaw;
			P.Image("Badge", P.Width / 2 - 22, P.Height / 2 - 135, 44, 41, Ink);
			P.Arrow(P.Width / 2, P.Height / 2 - 115, FMath::DegreesToRadians(Angle), Gold);
		}
	}
	Vending(P, User, Player, Config, PC);
	Crosshair(P, User, Config);
}
