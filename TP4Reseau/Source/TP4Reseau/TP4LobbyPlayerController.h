// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "TP4LobbyPlayerController.generated.h"

class UNetworkClockComponent;

UCLASS()
class TP4RESEAU_API ATP4LobbyPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
	ATP4LobbyPlayerController();

	// RPC appelée depuis le widget du client local vers le serveur
	UFUNCTION(Server, Reliable)
	void Server_SelectHero(TSubclassOf<ACharacter> HeroClass);
	
	UFUNCTION(BlueprintPure, Category = "Network Clock")
	UNetworkClockComponent* GetNetworkClock() const { return NetworkClock; }
	
	// Démarre le timer local d'affichage du compte à rebours (10 Hz)
	void StartCountdownDisplayTimer();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> LobbyWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> LobbyWidgetInstance;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network Clock", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNetworkClockComponent> NetworkClock;
	
private:
	// Timer local de rafraîchissement de l'affichage
	FTimerHandle CountdownDisplayTimerHandle;

	// Rafraîchit le texte du widget à partir de CountdownEndTime et de l'horloge
	void RefreshCountdownDisplay();
};
