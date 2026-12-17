// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "TP4ReseauPlayerController.h"
#include "TP4GameplayPlayerController.generated.h"

class UNetworkClockComponent;

UCLASS()
class TP4RESEAU_API ATP4GameplayPlayerController : public ATP4ReseauPlayerController
{
	GENERATED_BODY()
	
public:
	ATP4GameplayPlayerController();
	
	UFUNCTION(BlueprintPure, Category = "Network Clock")
	UNetworkClockComponent* GetNetworkClock() const { return NetworkClock; }
	
protected:
	virtual void BeginPlay() override;
	
private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network Clock", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNetworkClockComponent> NetworkClock;
};
