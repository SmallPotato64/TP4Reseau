// Fill out your copyright notice in the Description page of Project Settings.


#include "NetworkClockComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/Actor.h"

// Sets default values for this component's properties
UNetworkClockComponent::UNetworkClockComponent()
{

	PrimaryComponentTick.bCanEverTick = false;
}


// Called when the game starts
void UNetworkClockComponent::BeginPlay()
{
	Super::BeginPlay();

	// Côté serveur :
	// l'horloge est considérée synchronisée, Delta et RTT valent 0
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		bClockSynchronized = true;
		ServerWorldTimeDelta = 0.0;
		FilteredRTT = 0.0;
		return;
	}

	// Côté client : on démarre immédiatement le premier ping, puis le timer relance toutes les NetworkClockUpdateFrequency secondes
	if (IsClientSide())
	{
		SendClockPing();
		StartClockSyncTimer();
	}
	
}

void UNetworkClockComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopClockSyncTimer();
	Super::EndPlay(EndPlayReason);
}

double UNetworkClockComponent::GetServerWorldTime() const
{
	// Serveur : temps du monde directement
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	}

	// Client : temps local + Delta.
	const double LocalNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return LocalNow + ServerWorldTimeDelta;
}

void UNetworkClockComponent::ServerRequestWorldTime_Implementation(double ClientTimestamp)
{
	// Côté serveur : on répond immédiatement avec le temps serveur actuel.
	const double ServerTimestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ClientUpdateWorldTime(ClientTimestamp, ServerTimestamp);
}

void UNetworkClockComponent::ClientUpdateWorldTime_Implementation(
	double ClientTimestamp, double ServerTimestamp)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double RawRTT = Now - ClientTimestamp; // RTT = T2 - T1

	// Alimentation du tampon circulaire
	RTTBuffer[RTTWriteIndex] = RawRTT;
	RTTWriteIndex = (RTTWriteIndex + 1) % RTT_BUFFER_SIZE;
	RTTCount = FMath::Min(RTTCount + 1, RTT_BUFFER_SIZE);

	// Tant que le tampon n'est pas plein, on utilise le RTT brut
	// Une fois plein, on utilise le RTT filtré (élimination min/max)
	const double RTTToUse = (RTTCount < RTT_BUFFER_SIZE)
		? RawRTT
		: ComputeFilteredRTT();

	FilteredRTT = RTTToUse;

	// Delta = Ts - T1 - RTT/2
	// (hypothèse : latence symétrique)
	ServerWorldTimeDelta = ServerTimestamp - ClientTimestamp - (RTTToUse * 0.5);

	// L'horloge est considérée synchronisée dès la première réponse
	bClockSynchronized = true;
}

void UNetworkClockComponent::SendClockPing()
{
	if (!IsClientSide())
	{
		return;
	}

	const double ClientTimestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	ServerRequestWorldTime(ClientTimestamp);
}

double UNetworkClockComponent::ComputeFilteredRTT() const
{
	// Copie triée du tampon (taille fixe, pas d'allocation dynamique)
	double Sorted[RTT_BUFFER_SIZE];
	FMemory::Memcpy(Sorted, RTTBuffer, sizeof(RTTBuffer));

	// Tri simple
	for (int32 i = 0; i < RTT_BUFFER_SIZE - 1; ++i)
	{
		for (int32 j = i + 1; j < RTT_BUFFER_SIZE; ++j)
		{
			if (Sorted[j] < Sorted[i])
			{
				Swap(Sorted[i], Sorted[j]);
			}
		}
	}

	// On écarte le plus petit (indice 0) et le plus grand (indice 9), et on moyenne les 8 valeurs restantes
	double Sum = 0.0;
	for (int32 i = 1; i < RTT_BUFFER_SIZE - 1; ++i)
	{
		Sum += Sorted[i];
	}

	return Sum / static_cast<double>(RTT_BUFFER_SIZE - 2);
}

void UNetworkClockComponent::StartClockSyncTimer()
{
	if (!IsClientSide() || !GetWorld())
	{
		return;
	}

	StopClockSyncTimer(); // sécurité : évite un double timer

	GetWorld()->GetTimerManager().SetTimer(
		ClockSyncTimerHandle,
		this,
		&UNetworkClockComponent::SendClockPing,
		NetworkClockUpdateFrequency,
		true // boucle
	);
}

void UNetworkClockComponent::StopClockSyncTimer()
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ClockSyncTimerHandle);
	}
}

bool UNetworkClockComponent::IsClientSide() const
{
	// On est "côté client" si l'acteur propriétaire n'a pas l'autorité
	// Sur un Listen Server, l'hôte a l'autorité : il ne ping pas
	return GetOwner() && !GetOwner()->HasAuthority();
}