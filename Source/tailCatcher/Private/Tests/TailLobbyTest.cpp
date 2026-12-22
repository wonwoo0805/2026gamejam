#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Game/TailGameInstance.h"
#include "Game/TailGameMode.h"
#include "Game/TailGameState.h"
#include "Player/TailPlayerController.h"
#include "Player/TailPlayerState.h"

// Run in Level_Lobby standalone, or on a listen server with one connected client.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTailLobbyTest, "TailCatcher.Lobby.SelectedBots",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTailLobbyTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	}
	if (!World || !World->GetAuthGameMode() || !World->GetMapName().EndsWith(TEXT("Level_Lobby"))) return false;
	const int32 Humans = World->GetNetMode() == NM_ListenServer ? 2 : 1;
	if (!TestEqual(TEXT("Lobby player count"), World->GetAuthGameMode()->GetNumPlayers(), Humans)) return false;
	UTailGameInstance* GI = World->GetGameInstance<UTailGameInstance>();
	if (!TestNotNull(TEXT("Lobby game instance"), GI)) return false;

	TArray<UUserWidget*> Widgets;
	UClass* LobbyClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Backroom/Lobby/UI/WB_Lobby.WB_Lobby_C"));
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, LobbyClass);
	if (!TestEqual(TEXT("Lobby widget"), Widgets.Num(), 1)) return false;
	UButton* Add = Cast<UButton>(Widgets[0]->GetWidgetFromName(TEXT("AddBot")));
	UButton* Remove = Cast<UButton>(Widgets[0]->GetWidgetFromName(TEXT("DeleteBot")));
	UButton* Start = Cast<UButton>(Widgets[0]->GetWidgetFromName(TEXT("Start")));
	if (!TestTrue(TEXT("Lobby controls"), Add && Remove && Start)) return false;
	TestFalse(TEXT("No bots to remove"), Remove->GetIsEnabled());
	for (int32 Total = Humans; Total < 3; ++Total) Add->OnClicked.Broadcast();
	TestFalse(TEXT("Three participants cannot start"), Start->GetIsEnabled());
	Add->OnClicked.Broadcast();
	TestTrue(TEXT("Four participants can start"), Start->GetIsEnabled());
	for (int32 Total = 4; Total < 8; ++Total) Add->OnClicked.Broadcast();
	TestFalse(TEXT("Lobby full"), Add->GetIsEnabled());
	Remove->OnClicked.Broadcast();
	TestTrue(TEXT("Free slot after removing a bot"), Add->GetIsEnabled());
	Start->OnClicked.Broadcast();
	if (!TestEqual(TEXT("Selected bots saved"), GI->BotCount, 7 - Humans)) return false;

	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([this, GI, Humans, bTriedEarly = false]() mutable
	{
		UWorld* Match = GI->GetWorld();
		ATailGameMode* GM = Match ? Match->GetAuthGameMode<ATailGameMode>() : nullptr;
		if (!GM || !Match->HasBegunPlay()) return false;
		auto* Host = Cast<ATailPlayerController>(GI->GetFirstLocalPlayerController());
		if (!TestNotNull(TEXT("Host controller"), Host)) return true;
		if (GM->GetNumPlayers() < Humans)
		{
			if (!bTriedEarly)
			{
				bTriedEarly = true;
				Host->Server_RequestStartMatch();
				TestTrue(TEXT("Wait for travelling client"), GM->GetAlivePlayers().IsEmpty());
			}
			return false;
		}
		Host->Server_RequestStartMatch();
		Host->Server_RequestStartMatch();
		int32 Bots = 0;
		for (ATailPlayerState* Player : GM->GetAlivePlayers())
		{
			if (Player->IsABot() && Player->GetPawn()) ++Bots;
		}
		TestEqual(TEXT("Bot characters in match"), Bots, 7 - Humans);
		TestEqual(TEXT("No duplicates on repeated start"), Match->GetGameState()->PlayerArray.Num(), 7);
		return true;
	}, [this]() { AddError(TEXT("Lobby did not travel to match")); return true; }, 20.f));
	return true;
}

#endif
