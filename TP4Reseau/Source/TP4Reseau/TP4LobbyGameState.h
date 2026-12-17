// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TP4LobbyGameState.generated.h"

UCLASS()
class TP4RESEAU_API ATP4LobbyGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ATP4LobbyGameState();

	//Instant de fin du compte à rebours, exprimé en temps serveur. Répliqué une seule fois via RepNotify. Jamais mis à jour périodiquement
	UPROPERTY(ReplicatedUsing = OnRep_CountdownEndTime, BlueprintReadOnly, Category = "Lobby")
	double CountdownEndTime = -1.0;

	//Démarre le compte à rebours. Serveur uniquement. Ne fait rien si un compte à rebours est déjà actif (démarrage unique)
	void StartCountdown(double ServerNow, double Duration = 30.0);

	// Appelé sur les clients quand CountdownEndTime arrive par réplication
	UFUNCTION()
	void OnRep_CountdownEndTime();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
