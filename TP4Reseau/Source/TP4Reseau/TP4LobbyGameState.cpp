// Fill out your copyright notice in the Description page of Project Settings.


#include "TP4LobbyGameState.h"
#include "TP4LobbyPlayerController.h"
#include "Net/UnrealNetwork.h"

ATP4LobbyGameState::ATP4LobbyGameState()
{
	bReplicates = true;
}

void ATP4LobbyGameState::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Réplication standard : la valeur est envoyée aux clients dès qu'elle change
	DOREPLIFETIME(ATP4LobbyGameState, CountdownEndTime);
}

void ATP4LobbyGameState::StartCountdown(double ServerNow, double Duration)
{
	if (!HasAuthority())
	{
		return;
	}

	// Démarrage unique : si un compte à rebours est déjà lancé, on ne le relance pas
	if (CountdownEndTime > 0.0)
	{
		return;
	}

	CountdownEndTime = ServerNow + Duration;
	
	OnRep_CountdownEndTime();
}

void ATP4LobbyGameState::OnRep_CountdownEndTime()
{
	if (CountdownEndTime < 0.0)
	{
		return; // Pas de compte à rebours
	}

	// Trouver le PlayerController local et lui demander de démarrer son timer d'affichage.
	if (APlayerController* BasePC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		if (ATP4LobbyPlayerController* LobbyPC = Cast<ATP4LobbyPlayerController>(BasePC))
		{
			LobbyPC->StartCountdownDisplayTimer();
		}
	}
}