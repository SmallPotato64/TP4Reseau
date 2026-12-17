// Fill out your copyright notice in the Description page of Project Settings.


#include "TP4GameplayPlayerController.h"
#include "NetworkClockComponent.h"


ATP4GameplayPlayerController::ATP4GameplayPlayerController()
{
	NetworkClock = CreateDefaultSubobject<UNetworkClockComponent>(TEXT("NetworkClock"));
}

void ATP4GameplayPlayerController::BeginPlay()
{
	UE_LOG(LogTemp, Warning, TEXT("ATP4GameplayPlayerController: Begin play"));
	Super::BeginPlay();
	
	if (APawn* P = GetPawn())
	{
		UE_LOG(LogTemp, Warning, TEXT("Possessed Pawn: %s"), *P->GetClass()->GetName());
	}
	
	if (!IsLocalPlayerController())
	{
		return;
	}

	bShowMouseCursor = false;
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);

	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
}