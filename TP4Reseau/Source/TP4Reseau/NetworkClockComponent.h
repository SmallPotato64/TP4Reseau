// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NetworkClockComponent.generated.h"


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class TP4RESEAU_API UNetworkClockComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UNetworkClockComponent();

	// Estimation du temps serveur actuel
	UFUNCTION(BlueprintPure, Category = "Network Clock")
	double GetServerWorldTime() const;

	// Décalage Delta courant (Ts - T1 - RTT/2)
	UFUNCTION(BlueprintPure, Category = "Network Clock")
	double GetServerWorldTimeDelta() const { return ServerWorldTimeDelta; }

	// RTT filtré courant (utile pour le Server Rewind)
	UFUNCTION(BlueprintPure, Category = "Network Clock")
	double GetRoundTripTime() const { return FilteredRTT; }

	// True dès la première réponse reçue (ou immédiatement côté serveur)
	UFUNCTION(BlueprintPure, Category = "Network Clock")
	bool IsClockSynchronized() const { return bClockSynchronized; }
	
	
	//Ping appelé par le client propriétaire.
	// Unreliable car un paquet perdu sera simplement remplacé par le suivant
	UFUNCTION(Server, Unreliable)
	void ServerRequestWorldTime(double ClientTimestamp);

	// Pong appelé par le serveur vers le client propriétaire.
	UFUNCTION(Client, Unreliable)
	void ClientUpdateWorldTime(double ClientTimestamp, double ServerTimestamp);
	
	// Période de resynchronisation en secondes
	UPROPERTY(EditDefaultsOnly, Category = "Network Clock", meta = (ClampMin = "0.1"))
	double NetworkClockUpdateFrequency = 1.0;
	
protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Décalage à ajouter au temps local pour obtenir le temps serveur
	double ServerWorldTimeDelta = 0.0;

	// Dernier RTT filtré
	double FilteredRTT = 0.0;

	// True dès la première réponse (ou côté serveur)
	bool bClockSynchronized = false;
	
	static constexpr int32 RTT_BUFFER_SIZE = 10;

	double RTTBuffer[RTT_BUFFER_SIZE] = {};
	int32 RTTWriteIndex = 0;
	int32 RTTCount = 0;

	FTimerHandle ClockSyncTimerHandle;
	
	// Envoie un ping au serveur (côté client uniquement)
	void SendClockPing();

	// Calcule le RTT filtré à partir du tampon circulaire
	double ComputeFilteredRTT() const;

	// Démarre le timer de resynchronisation
	void StartClockSyncTimer();

	// Arrête le timer de resynchronisation
	void StopClockSyncTimer();

	// Retourne true si ce composant est côté client (pas d'autorité)
	bool IsClientSide() const;
		
};
