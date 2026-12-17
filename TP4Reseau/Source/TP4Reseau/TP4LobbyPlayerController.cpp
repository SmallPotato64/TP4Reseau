// Fill out your copyright notice in the Description page of Project Settings.


#include "TP4LobbyPlayerController.h"
#include "TP4LobbyGameMode.h"
#include "Blueprint/UserWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "NetworkClockComponent.h"
#include "TP4LobbyGameState.h"
#include "TP4LobbyWidget.h"


class ATP4LobbyGameState;

ATP4LobbyPlayerController::ATP4LobbyPlayerController()
{
	NetworkClock = CreateDefaultSubobject<UNetworkClockComponent>(TEXT("NetworkClock"));
}

void ATP4LobbyPlayerController::StartCountdownDisplayTimer()
{
	GetWorldTimerManager().SetTimer(
		CountdownDisplayTimerHandle,
		this,
		&ATP4LobbyPlayerController::RefreshCountdownDisplay,
		0.1f,
		true
	);
}

void ATP4LobbyPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	bShowMouseCursor = true;
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	if (LobbyWidgetClass && !LobbyWidgetInstance)
	{
		LobbyWidgetInstance = CreateWidget<UUserWidget>(this, LobbyWidgetClass);
		if (LobbyWidgetInstance)
		{
			LobbyWidgetInstance->AddToViewport();
			InputMode.SetWidgetToFocus(LobbyWidgetInstance->TakeWidget());
			SetInputMode(InputMode);
		}
	}
}

void ATP4LobbyPlayerController::RefreshCountdownDisplay()
{
	// Récupérer le GameState du lobby.
	ATP4LobbyGameState* LGS = GetWorld() ? GetWorld()->GetGameState<ATP4LobbyGameState>() : nullptr;
	if (!LGS || LGS->CountdownEndTime < 0.0)
	{
		// Le compte à rebours n'est plus actif : on arrête le timer
		GetWorldTimerManager().ClearTimer(CountdownDisplayTimerHandle);
		return;
	}

	// Trouver le widget de lobby (créé dans BeginPlay)
	UTP4LobbyWidget* LobbyWidget = Cast<UTP4LobbyWidget>(LobbyWidgetInstance);
	if (!LobbyWidget)
	{
		return;
	}

	// Tant que l'horloge n'est pas synchronisée, on affiche "Synchronisation…"
	const UNetworkClockComponent* Clock = GetNetworkClock();
	const bool bClockReady = Clock && Clock->IsClockSynchronized();

	if (!bClockReady)
	{
		LobbyWidget->UpdateCountdownDisplay(-1.0f, false); // false = pas synchro
		return;
	}

	// Calcul local du temps restant : CountdownEndTime - GetServerWorldTime()
	const double Remaining = LGS->CountdownEndTime - Clock->GetServerWorldTime();

	if (Remaining <= 0.0)
	{
		// Compte à rebours terminé côté client : on affiche 0 et on arrête le timer
		LobbyWidget->UpdateCountdownDisplay(0.0f, true);
		GetWorldTimerManager().ClearTimer(CountdownDisplayTimerHandle);
		return;
	}

	LobbyWidget->UpdateCountdownDisplay(static_cast<float>(Remaining), true);
}

void ATP4LobbyPlayerController::Server_SelectHero_Implementation(TSubclassOf<ACharacter> HeroClass)
{
	// S'exécute uniquement sur le serveur
	if (!HasAuthority())
	{
		return;
	}

	if (ATP4LobbyGameMode* LobbyGM = GetWorld()->GetAuthGameMode<ATP4LobbyGameMode>())
	{
		LobbyGM->RequestSelectHero(this, HeroClass);
	}
}
