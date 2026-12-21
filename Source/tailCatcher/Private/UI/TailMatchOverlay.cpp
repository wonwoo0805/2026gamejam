#include "TailMatchOverlay.h"

#include "TailHudPaint.h"
#include "Character/TailCharacter.h"
#include "Character/TailStatusComponent.h"
#include "Core/TailGameConfig.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Game/TailGameMode.h"
#include "Game/TailGameState.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Items/ItemDefinition.h"
#include "Player/TailPlayerState.h"
#include "UObject/ConstructorHelpers.h"

UTailMatchOverlay::UTailMatchOverlay(const FObjectInitializer& Initializer) : Super(Initializer)
{
	if (IsRunningDedicatedServer()) return;

	// Hard references keep the selected textures in cooked games too. No file I/O during paint.
	auto LoadBrush = [this](FName Key, const FString& Path)
	{
		ConstructorHelpers::FObjectFinder<UTexture2D> Asset(*Path);
		if (Asset.Succeeded())
		{
			FSlateBrush& Brush = Art.Add(Key);
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.SetResourceObject(Asset.Object);
		}
	};
	const TCHAR* Parts[] = {
		TEXT("Wordmark"), TEXT("Badge"), TEXT("Gloss"), TEXT("Underline"), TEXT("TimePanel"), TEXT("TimeTitle"),
		TEXT("Clock"), TEXT("ClockAlert"), TEXT("Slash"), TEXT("SlashAlert"), TEXT("Alive"), TEXT("Target"),
		TEXT("Slot"), TEXT("EmptySlot"), TEXT("Plus"), TEXT("Key1"), TEXT("Key2"), TEXT("Crosshair"), TEXT("Brackets"),
		TEXT("Prompt"), TEXT("KeyF"), TEXT("DrawItem"), TEXT("Drawing"), TEXT("Refill"), TEXT("DrawFill"), TEXT("RefillFill"),
		TEXT("Status"), TEXT("Shield"), TEXT("Stun"), TEXT("Ghost"), TEXT("Bolt"), TEXT("Sync"), TEXT("Eye"), TEXT("Aim"),
		TEXT("Watch"), TEXT("Notice"), TEXT("Out"), TEXT("Swap"), TEXT("StartPlate"), TEXT("StartText"), TEXT("Countdown"),
		TEXT("Hint"), TEXT("Award"), TEXT("RankTitle"), TEXT("Row"), TEXT("Colon")
	};
	for (const TCHAR* Part : Parts)
	{
		LoadBrush(Part, FString(TEXT("/Game/TailUI/Textures/")) + Part);
	}
	for (int32 I = 0; I < 10; ++I)
	{
		LoadBrush(FName(TEXT("Bib"), I + 1), FString::Printf(TEXT("/Game/TailUI/Textures/Bib%d"), I));
		LoadBrush(FName(TEXT("Digit"), I + 1), FString::Printf(TEXT("/Game/TailUI/Textures/Digit%d"), I));
	}

	LoadBrush("Fluid", TEXT("/Game/phbpsb/item_image/energy_drink"));
	LoadBrush("Wadadak", TEXT("/Game/phbpsb/item_image/wadadak_candy"));
	LoadBrush("Banana", TEXT("/Game/phbpsb/item_image/banana"));
	LoadBrush("Chocolate", TEXT("/Game/phbpsb/item_image/choco_bar"));
	LoadBrush("Disguise", TEXT("/Game/phbpsb/item_image/rainbow_candy"));
	LoadBrush("Reveal", TEXT("/Game/phbpsb/item_image/eye_candy"));
	LoadBrush("Counter", TEXT("/Game/phbpsb/item_image/vomit_jelly"));
}

void UTailMatchOverlay::Notify(FName Icon, FString Label)
{
	if (Notices.Num() >= 2) Notices.RemoveAt(0);
	Notices.Add({Icon, MoveTemp(Label), 2.1f});
}

void UTailMatchOverlay::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	const ATailGameState* Game = GetWorld()->GetGameState<ATailGameState>();
	ATailPlayerState* Player = GetOwningPlayerState<ATailPlayerState>();
	if (!Game || !Player) return;

	if (LastPlayer != Player || LastPhase != Game->GetMatchPhase())
	{
		LastPlayer = Player;
		LastPhase = Game->GetMatchPhase();
		Notices.Reset();
		LivingNumbers.Reset();
		LastTarget = INDEX_NONE;
	}
	if (LastPhase != ETailMatchPhase::InProgress) return;

	for (FNotice& Notice : Notices) Notice.Remaining -= DeltaSeconds;
	Notices.RemoveAll([](const FNotice& Notice) { return Notice.Remaining <= 0; });

	for (APlayerState* Base : Game->PlayerArray)
	{
		const ATailPlayerState* Other = Cast<ATailPlayerState>(Base);
		if (!Other || Other->GetTailNumber() == INDEX_NONE) continue;
		const int32 Id = Other->GetTailNumber();
		if (Other->IsAlive()) LivingNumbers.Add(Id);
		else if (LivingNumbers.Remove(Id)) Notify("Out", FString::Printf(TEXT("%02d번 탈락"), Id + 1));
	}
	if (const ATailPlayerState* Target = Player->GetTargetPlayerState())
	{
		const int32 Id = Target->GetTailNumber();
		if (LastTarget != INDEX_NONE && Id != INDEX_NONE && Id != LastTarget)
		{
			Notify("Swap", FString::Printf(TEXT("목표 변경   %02d번"), Id + 1));
		}
		LastTarget = Id;
	}
}

int32 UTailMatchOverlay::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	using namespace TailUI;
	Layer = Super::NativePaint(Args, Geometry, Cull, Out, Layer, Style, bEnabled);
	APlayerController* PC = GetOwningPlayer();
	const ATailPlayerState* Player = GetOwningPlayerState<ATailPlayerState>();
	const ATailGameState* Game = GetWorld() ? GetWorld()->GetGameState<ATailGameState>() : nullptr;
	if (!PC || !Player || !Game || !PC->GetHUD() || !PC->GetHUD()->bShowHUD) return Layer;

	FPaint P(Geometry, Out, Layer, Art);
	const float X = P.Width / 2, Y = P.Height / 2;
	switch (Game->GetMatchPhase())
	{
	case ETailMatchPhase::Lobby:
		P.Image("Wordmark", X - 144, P.Height - 174, 359, 64);
		P.Image("Hint", X - 175, P.Height - 108, 350, 57);
		P.Text(PC->HasAuthority() ? TEXT("[ ENTER ]   경기 시작") : TEXT("방장의 시작을 기다리는 중"),
			X, P.Height - 80, 17, PC->HasAuthority() ? Gold : Cream, 304);
		return P.Layer;

	case ETailMatchPhase::Ended:
		DrawResults(P, *Game, *Player);
		return P.Layer;

	case ETailMatchPhase::Countdown:
	{
		P.Shade(FLinearColor(0.005f, 0.024f, 0.024f, 0.35f));
		DrawHeader(P, *Game, *Player);
		P.Image("Countdown", X - 133, Y - 135, 266, 270);
		P.Image("StartPlate", X - 94, Y - 166, 188, 54);
		P.Image("StartText", X - 49, Y - 152, 98, 26);
		const int32 Count = FMath::Max(1, FMath::CeilToInt(Game->GetPhaseTimeRemaining()));
		if (Count < 10) P.Image(FName(TEXT("Digit"), Count + 1), X - 54, Y - 90, 108, 176);
		else P.Text(FString::FromInt(Count), X, Y, 68, Cream, 160);
		if (const ATailPlayerState* Target = Player->GetTargetPlayerState())
		{
			P.Image("Hint", X - 175, Y + 146, 350, 57);
			P.Text(FString::Printf(TEXT("목표 %02d번을 기억해!"), Target->GetTailNumber() + 1),
				X, Y + 174, 20, Cream, 300);
		}
		return P.Layer;
	}
	case ETailMatchPhase::InProgress:
		break;
	}

	DrawHeader(P, *Game, *Player);
	const ATailCharacter* User = Cast<ATailCharacter>(PC->GetPawn());
	if (!Player->IsAlive())
	{
		const ATailCharacter* Watching = Cast<ATailCharacter>(PC->GetViewTarget());
		const ATailPlayerState* Viewed = Watching ? Watching->GetTailPlayerState() : nullptr;
		P.Image("Hint", X - 175, P.Height - 104, 350, 57);
		const FString Label = Viewed ? FString::Printf(TEXT("%02d번 관전 중"), Viewed->GetTailNumber() + 1) : TEXT("관전 중");
		P.Text(Label + TEXT("    [SPACE] 다음"), X, P.Height - 76, 16, Cream, 310);
		return P.Layer;
	}
	if (!User) return P.Layer;

	const ATailGameMode* Mode = GetWorld()->GetAuthGameMode<ATailGameMode>();
	if (!Mode) Mode = Game->GetDefaultGameMode<ATailGameMode>();
	const UTailGameConfig* Config = Mode ? Mode->GetConfig() : nullptr;
	DrawWorld(P, *Game, *User, *Player, Config ? *Config : *GetDefault<UTailGameConfig>());
	DrawEffects(P, *User, *Player);
	DrawInventory(P, *Player);
	return P.Layer;
}

void UTailMatchOverlay::DrawHeader(TailUI::FPaint& P, const ATailGameState& Game, const ATailPlayerState& Player) const
{
	using namespace TailUI;
	int32 Alive = 0, Total = 0;
	for (APlayerState* Base : Game.PlayerArray)
	{
		if (const ATailPlayerState* Other = Cast<ATailPlayerState>(Base))
		{
			++Total;
			if (Other->IsAlive()) ++Alive;
		}
	}
	const float Center = P.Width / 2;
	P.Image("Alive", Center - 75, 34, 149, 59);
	P.Text(FString::FromInt(Alive), Center + 22, 61, 17, Gold, 18);
	P.Text(FString::Printf(TEXT("/ %d"), Total), Center + 46, 62, 14, Sage, 30);

	if (Player.IsAlive())
	{
		const int32 Seconds = FMath::Max(0, FMath::CeilToInt(Player.GetRemainingTime()));
		const bool bAlert = Seconds <= 10;
		P.Image("TimePanel", 41, 35, 310, 107);
		P.Badge(53, 47, 84, Player.GetTailNumber(), Player.GetTrueColor());
		P.Image(bAlert ? "ClockAlert" : "Clock", 154, 50, 18, 21.5f);
		P.Image("TimeTitle", 180, 53.5f, 48, 17);
		P.Timer(148, 66, Seconds, bAlert);
		for (int32 I = 0; I < 3; ++I) P.Image(bAlert ? "SlashAlert" : "Slash", 291 + 12 * I, 86, 16, 28);

		if (const ATailPlayerState* Target = Player.GetTargetPlayerState())
		{
			P.Image("Target", P.Width - 274, 35, 234, 107);
			P.Badge(P.Width - 137, 47, 84, Target->GetTailNumber(), Target->GetDisplayColor());
		}
	}

	// WBP_HUD uses the space directly below the player's clock for its chain ring.
	float Y = 149;
	for (const FNotice& Notice : Notices)
	{
		const float Alpha = FMath::Clamp(Notice.Remaining * 4.f, 0.f, 1.f);
		const float Left = P.Width - 277 + 14 * (1.f - Alpha);
		P.Image("Notice", Left, Y, 239, 63, FLinearColor::White.CopyWithNewOpacity(Alpha));
		P.Image(Notice.Icon, Left + 16, Y + 17, 28, 25, FLinearColor::White.CopyWithNewOpacity(Alpha));
		P.Text(Notice.Label, Left + 134, Y + 29, 16, Cream.CopyWithNewOpacity(Alpha), 170);
		Y += 64;
	}
}

void UTailMatchOverlay::DrawInventory(TailUI::FPaint& P, const ATailPlayerState& Player) const
{
	using namespace TailUI;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float Left = P.Width - 272 + 112 * Index, Top = P.Height - 156;
		const UItemDefinition* Item = Player.GetItemInSlot(Index);
		P.Image(Item ? "Slot" : "EmptySlot", Left, Top, 120, 120);
		if (Item)
		{
			// An explicit data asset icon takes precedence over the built-in item art.
			FName Icon;
			const TCHAR* Label = nullptr;
			switch (Item->Kind)
			{
			case ETailItem::Fluid:        Icon = "Fluid";     Label = TEXT("유체화"); break;
			case ETailItem::Wadadak:      Icon = "Wadadak";   Label = TEXT("와다닥"); break;
			case ETailItem::Banana:       Icon = "Banana";    Label = TEXT("바나나"); break;
			case ETailItem::Chocolate:    Icon = "Chocolate"; Label = TEXT("초콜릿"); break;
			case ETailItem::Counter:      Icon = "Counter";   Label = TEXT("반격"); break;
			case ETailItem::Disguise:     Icon = "Disguise";  Label = TEXT("위장"); break;
			case ETailItem::RevealTarget: Icon = "Reveal";    Label = TEXT("목표 탐지"); break;
			case ETailItem::Teleport:     Icon = "Bolt";      Label = TEXT("순간이동"); break;
			case ETailItem::Reverse:      Icon = "Sync";      Label = TEXT("순서 반전"); break;
			case ETailItem::Shuffle:                          Label = TEXT("순서 섞기"); break;
			case ETailItem::Invisible:    Icon = "Ghost";     Label = TEXT("투명화"); break;
			default: break;
			}

			const FSlateBrush* Brush = Art.Find(Icon);
			FSlateBrush Override;
			if (Item->Icon)
			{
				Override.DrawAs = ESlateBrushDrawType::Image;
				Override.SetResourceObject(Item->Icon);
				Brush = &Override;
			}
			const bool bSymbol = !Item->Icon && (Icon == "Bolt" || Icon == "Ghost" || Icon == "Sync");
			if (Brush)
			{
				const UTexture2D* Texture = Cast<UTexture2D>(Brush->GetResourceObject());
				const float Ratio = Texture ? float(Texture->GetSizeX()) / FMath::Max(Texture->GetSizeY(), 1) : 1.f;
				const float Side = bSymbol ? 54 : 78;
				const float W = Side * FMath::Min(1.f, Ratio);
				const float H = Side / FMath::Max(1.f, Ratio);
				P.Box(*Brush, Left + 61 - W / 2, Top + 47 - H / 2, W, H, bSymbol ? Ink : FLinearColor::White);
			}
			else P.Text(TEXT("?"), Left + 61, Top + 46, 37, Ink, 64);

			const FString Name = Label ? FString(Label) : Item->DisplayName.ToString();
			P.Image("Hint", Left + 7, Top - 32, 108, 30);
			P.Text(Name, Left + 61, Top - 17, 13, Cream, 92);
		}
		else P.Image("Plus", Left + 50, Top + 39, 22, 22);
		P.Image(Index == 0 ? "Key1" : "Key2", Left + (Index == 0 ? 19 : 16.5f), Top + 84, Index == 0 ? 8.5f : 13.f, 17);
	}
}

void UTailMatchOverlay::DrawEffects(TailUI::FPaint& P, const ATailCharacter& User, const ATailPlayerState& Player) const
{
	using namespace TailUI;
	// Only status flags are replicated. Show each active effect until the server clears it.
	int32 EffectIndex = 0;
	auto Show = [&P, &EffectIndex](FName Icon, const TCHAR* Label, FLinearColor Color)
	{
		const float X = 41 + 192 * (EffectIndex / 4);
		const float Y = P.Height - 112 - 64 * (EffectIndex % 4);
		P.Image("Status", X, Y, 181, 57);
		P.Image(Icon, X + 16, Y + 15, 23, 23, Color);
		P.Text(Label, X + 105, Y + 26, 15, Cream, 107);
		++EffectIndex;
	};
	const UTailStatusComponent* Status = User.GetStatus();
	if (User.IsStunned()) Show("Stun", TEXT("스턴"), Gold);
	if (User.IsCasting()) Show("Watch", TEXT("시전 중"), Sage);
	if (User.IsInvincible()) Show("Shield", TEXT("무적"), Mint);
	if (User.IsInvisible()) Show("Ghost", TEXT("투명화"), FColor(206, 164, 254));
	if (Status && Status->HasStatus(ETailStatus::HitBoost)) Show("Bolt", TEXT("피격 가속"), Gold);
	if (Status && Status->HasStatus(ETailStatus::Counter)) Show("Shield", TEXT("반격 대기"), Coral);
	if (Status && Status->HasStatus(ETailStatus::Fluid)) Show("Bolt", TEXT("유체화"), Mint);
	if (!Player.GetDisplayColor().Equals(Player.GetTrueColor())) Show("Eye", TEXT("위장"), Player.GetDisplayColor());
	if (User.GetRevealedTarget()) Show("Aim", TEXT("목표 탐지"), Gold);
}

void UTailMatchOverlay::DrawResults(TailUI::FPaint& P, const ATailGameState& Game, const ATailPlayerState& Player) const
{
	using namespace TailUI;
	const float X = P.Width / 2, Y = P.Height / 2;
	P.Shade(FLinearColor(0.005f, 0.022f, 0.026f, 1.f));
	P.Image("Wordmark", X - 588, Y - 375, 270, 48);
	P.Image("RankTitle", X - 577, Y - 303, 203, 52);
	const int32 Count = Game.Rankings.Num();
	const float RowHeight = FMath::Min(65.f, 510.f / FMath::Max(Count, 1));
	if (Count == 0)
	{
		P.Text(TEXT("무승부"), X, Y, 48, Gold, 420);
	}
	for (int32 Rank = 0; Rank < Count; ++Rank)
	{
		const int32 Number = Game.Rankings[Rank];
		const ATailPlayerState* Ranked = nullptr;
		for (APlayerState* Base : Game.PlayerArray)
		{
			const ATailPlayerState* Other = Cast<ATailPlayerState>(Base);
			if (Other && Other->GetTailNumber() == Number) { Ranked = Other; break; }
		}
		const FLinearColor Color = Ranked ? Ranked->GetTrueColor() : Sage;
		const FString Name = Ranked && !Ranked->GetPlayerName().IsEmpty()
			? Ranked->GetPlayerName() : FString::Printf(TEXT("%02d번"), Number + 1);
		const bool bMine = Number == Player.GetTailNumber();
		const float Center = Y - 188 + Rank * RowHeight;
		P.Image("Row", X - 580, Center - RowHeight * .45f, 614, RowHeight * .9f,
			bMine ? Gold : Rank == 0 ? Mint : FLinearColor(FColor(35, 70, 70)));
		const FLinearColor Foreground = bMine || Rank == 0 ? Ink : Cream;
		P.Text(FString::Printf(TEXT("%d위"), Rank + 1), X - 527, Center, 17, Foreground, 70);
		P.Badge(X - 467, Center - 21, 45, Number, Color);
		P.Text(Name, X - 254, Center, 16, Foreground, 292);
		if (bMine) P.Text(TEXT("나"), X - 28, Center, 15, Ink, 50);

		if (Rank == 0)
		{
			P.Image("Award", X + 111, Y - 189, 484, 322);
			P.Badge(X + 311, Y - 85, 84, Number, Color);
			P.Text(Name, X + 353, Y + 30, 21, Cream, 378);
			P.Text(bMine ? TEXT("내가 우승!") : TEXT("최종 우승"), X + 353, Y + 92, 23, Ink, 268);
		}
	}
	P.Text(FString::Printf(TEXT("%d초 후 다시 시작"), FMath::CeilToInt(Game.GetPhaseTimeRemaining())),
		X, Y + 349, 17, Sage, 380);
}
