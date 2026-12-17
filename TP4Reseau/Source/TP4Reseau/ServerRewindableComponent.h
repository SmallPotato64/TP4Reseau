// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ServerRewindableComponent.generated.h"

class UCapsuleComponent;

// Un échantillon de l'historique de la capsule
USTRUCT()
struct FRewindSample
{
	GENERATED_BODY()

	double Time = 0.0;
	FVector Location = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
};


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class TP4RESEAU_API UServerRewindableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
    UServerRewindableComponent();

    // Active/désactive le rembobinage - false = test sur position actuelle
    UPROPERTY(EditAnywhere, Category = "Rewind")
    bool bEnableRewind = true;

    // Dessine la capsule actuelle (rouge) et rembobinée (vert) + le trace
    UPROPERTY(EditAnywhere, Category = "Rewind")
    bool bDrawRewindDebug = false;

    // Fenêtre d'historique minimale en secondes
    UPROPERTY(EditDefaultsOnly, Category = "Rewind", meta = (ClampMin = "0.1"))
    float MaxRewindTime = 0.5f;

    // Fréquence d'échantillonnage en Hz
    UPROPERTY(EditDefaultsOnly, Category = "Rewind", meta = (ClampMin = "10.0"))
    float SampleRateHz = 60.0f;

    // Rembobine la capsule à TargetTime, exécute le line trace, restaure
    // Retourne true si le trace touche quelque chose
	bool RewindAndTest(double TargetTime, const FVector& TraceStart, const FVector& TraceDir, float TraceLength, FHitResult& OutHit, AActor* Shooter = nullptr);

    // Dessine l'état actuel (rouge) et rembobiné (vert) pour le débogage
    void DrawRewindDebug(double TargetTime, const FVector& TraceStart, const FVector& TraceEnd) const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

private:
    UPROPERTY()
    TObjectPtr<UCapsuleComponent> RewindCapsule;

    // Tampon circulaire alloué une seule fois
    TArray<FRewindSample> Samples;
    int32 SampleWriteIndex = 0;
    int32 SampleCount = 0;
    double SampleInterval = 1.0 / 60.0;
    int32 MaxSamples = 0;
    double LastSampleTime = -1.0;

    bool IsServer() const;

    void CaptureSample(double Now);
    bool FindBracketingSamples(double TargetTime, FRewindSample& OutPrev, FRewindSample& OutNext) const;
    FRewindSample Interpolate(const FRewindSample& A, const FRewindSample& B, double T) const;

		
};
