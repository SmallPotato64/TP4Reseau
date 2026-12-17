// Fill out your copyright notice in the Description page of Project Settings.


#include "ServerRewindableComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

// Sets default values for this component's properties
UServerRewindableComponent::UServerRewindableComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

bool UServerRewindableComponent::IsServer() const
{
    return GetOwner() && GetOwner()->HasAuthority();
}

void UServerRewindableComponent::BeginPlay()
{
    Super::BeginPlay();

    if (!IsServer())
    {
        return;
    }

    // Créer la capsule dédiée QueryOnly
    RewindCapsule = NewObject<UCapsuleComponent>(GetOwner(), TEXT("RewindCapsule"));
    RewindCapsule->SetupAttachment(GetOwner()->GetRootComponent());
    RewindCapsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    RewindCapsule->SetCollisionResponseToAllChannels(ECR_Ignore);
    RewindCapsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    RewindCapsule->SetHiddenInGame(true);
    RewindCapsule->RegisterComponent();

    // Aligner la taille sur la capsule du Character
    if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
    {
        if (UCapsuleComponent* CharCapsule = Char->GetCapsuleComponent())
        {
            RewindCapsule->SetCapsuleSize(
                CharCapsule->GetScaledCapsuleRadius(),
                CharCapsule->GetScaledCapsuleHalfHeight());
        }
    }

    // Tampon circulaire de taille fixe
    SampleInterval = 1.0 / static_cast<double>(SampleRateHz);
    MaxSamples = FMath::CeilToInt(MaxRewindTime * SampleRateHz) + 2;
    Samples.SetNum(MaxSamples);
    SampleWriteIndex = 0;
    SampleCount = 0;
    LastSampleTime = GetWorld()->GetTimeSeconds();
}

void UServerRewindableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Super::EndPlay(EndPlayReason);
}

void UServerRewindableComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                                FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!IsServer())
    {
        return;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - LastSampleTime >= SampleInterval)
    {
        CaptureSample(Now);
        LastSampleTime = Now;
    }
}

void UServerRewindableComponent::CaptureSample(double Now)
{
    FRewindSample& S = Samples[SampleWriteIndex];
    S.Time = Now;
    S.Location = RewindCapsule->GetComponentLocation();
    S.Rotation = RewindCapsule->GetComponentQuat();

    SampleWriteIndex = (SampleWriteIndex + 1) % MaxSamples;
    SampleCount = FMath::Min(SampleCount + 1, MaxSamples);
}

bool UServerRewindableComponent::FindBracketingSamples(double TargetTime, FRewindSample& OutPrev, FRewindSample& OutNext) const
{
    UE_LOG(LogTemp, Warning, TEXT("FindBracketingSamples: SampleCount=%d, TargetTime=%.3f"), SampleCount, TargetTime);
    
    if (SampleCount >= 2)
    {
        const int32 OldestIdx = (SampleWriteIndex - SampleCount + MaxSamples) % MaxSamples;
        const int32 NewestIdx = (SampleWriteIndex - 1 + MaxSamples) % MaxSamples;
        UE_LOG(LogTemp, Warning, TEXT("  OldestTime=%.3f, NewestTime=%.3f"), Samples[OldestIdx].Time, Samples[NewestIdx].Time);
    }
    
    if (SampleCount < 2)
    {
        return false;
    }

    // Parcourir chronologiquement le tampon circulaire
    const int32 OldestIndex = (SampleWriteIndex - SampleCount + MaxSamples) % MaxSamples;

    const FRewindSample* Prev = nullptr;
    const FRewindSample* Next = nullptr;

    for (int32 i = 0; i < SampleCount; ++i)
    {
        const int32 Idx = (OldestIndex + i) % MaxSamples;
        const FRewindSample& S = Samples[Idx];

        if (S.Time <= TargetTime)
        {
            Prev = &S;
        }
        if (S.Time >= TargetTime && !Next)
        {
            Next = &S;
        }

        if (Next && Prev && S.Time > TargetTime)
        {
            break;
        }
    }

    if (!Prev || !Next)
    {
        return false;
    }

    OutPrev = *Prev;
    OutNext = *Next;
    return true;
}

FRewindSample UServerRewindableComponent::Interpolate(
    const FRewindSample& A, const FRewindSample& B, double T) const
{
    FRewindSample Result;
    Result.Time = T;

    const double Span = B.Time - A.Time;
    const double Alpha = (Span > KINDA_SMALL_NUMBER) ? (T - A.Time) / Span : 1.0;

    Result.Location = FMath::Lerp(A.Location, B.Location, Alpha);
    Result.Rotation = FQuat::Slerp(A.Rotation, B.Rotation, Alpha);

    return Result;
}

bool UServerRewindableComponent::RewindAndTest(double TargetTime, const FVector& TraceStart, const FVector& TraceDir, float TraceLength, FHitResult& OutHit, AActor* Shooter)
{
    if (!IsServer() || !RewindCapsule)
    {
        return false;
    }

    // Sauvegarder la transformation actuelle
    const FVector OriginalLocation = RewindCapsule->GetComponentLocation();
    const FQuat OriginalRotation = RewindCapsule->GetComponentQuat();

    FVector TestLocation = OriginalLocation;
    FQuat TestRotation = OriginalRotation;

    if (bEnableRewind)
    {
        FRewindSample Prev, Next;
        if (FindBracketingSamples(TargetTime, Prev, Next))
        {
            const FRewindSample Interp = Interpolate(Prev, Next, TargetTime);
            TestLocation = Interp.Location;
            TestRotation = Interp.Rotation;
        }
        else
        {
            // Pas d'échantillons encadrants : on teste sur la position actuelle
            TestLocation = OriginalLocation;
            TestRotation = OriginalRotation;
        }
    }

    // Déplacer sans sweep, en téléportant l'état physique
    RewindCapsule->SetWorldLocationAndRotation(
        TestLocation, TestRotation, false, nullptr, ETeleportType::TeleportPhysics);

    // Dessin de débogage avant le trace
    if (bDrawRewindDebug)
    {
        DrawDebugCapsule(GetWorld(), OriginalLocation,
                         RewindCapsule->GetScaledCapsuleHalfHeight(),
                         RewindCapsule->GetScaledCapsuleRadius(),
                         OriginalRotation, FColor::Red, false, 2.0f);
        DrawDebugCapsule(GetWorld(), TestLocation,
                         RewindCapsule->GetScaledCapsuleHalfHeight(),
                         RewindCapsule->GetScaledCapsuleRadius(),
                         TestRotation, FColor::Green, false, 2.0f);
    }

    // Line trace
    const FVector TraceEnd = TraceStart + TraceDir * TraceLength;
    FCollisionQueryParams Params;
    Params.bTraceComplex = false;
    
    // Ignorer le tireur pour éviter que sa propre capsule de rewind intercepte le trace
    if (Shooter)
    {
        Params.AddIgnoredActor(Shooter);
    }

    const bool bHit = GetWorld()->LineTraceSingleByChannel(
        OutHit, TraceStart, TraceEnd, ECC_Visibility, Params);

    UE_LOG(LogTemp, Warning, TEXT("RewindAndTest: bHit=%d, HitActor=%s"), bHit, bHit ? *GetNameSafe(OutHit.GetActor()) : TEXT("None"));
    
    // Restaurer la capsule dans la même frame
    RewindCapsule->SetWorldLocationAndRotation(
        OriginalLocation, OriginalRotation, false, nullptr, ETeleportType::TeleportPhysics);

    if (bDrawRewindDebug)
    {
        DrawDebugLine(GetWorld(), TraceStart,
                      bHit ? OutHit.ImpactPoint : TraceEnd,
                      bHit ? FColor::Green : FColor::Red, false, 2.0f);
    }

    return bHit;
}

void UServerRewindableComponent::DrawRewindDebug(
    double TargetTime, const FVector& TraceStart, const FVector& TraceEnd) const
{
    if (!RewindCapsule || !bDrawRewindDebug)
    {
        return;
    }

    const FVector CurrentLoc = RewindCapsule->GetComponentLocation();
    const FQuat CurrentRot = RewindCapsule->GetComponentQuat();

    DrawDebugCapsule(GetWorld(), CurrentLoc,
                     RewindCapsule->GetScaledCapsuleHalfHeight(),
                     RewindCapsule->GetScaledCapsuleRadius(),
                     CurrentRot, FColor::Red, false, 2.0f);

    FRewindSample Prev, Next;
    if (FindBracketingSamples(TargetTime, Prev, Next))
    {
        const FRewindSample Interp = Interpolate(Prev, Next, TargetTime);
        DrawDebugCapsule(GetWorld(), Interp.Location,
                         RewindCapsule->GetScaledCapsuleHalfHeight(),
                         RewindCapsule->GetScaledCapsuleRadius(),
                         Interp.Rotation, FColor::Green, false, 2.0f);
    }

    DrawDebugLine(GetWorld(), TraceStart, TraceEnd, FColor::Yellow, false, 2.0f);
}