// Copyright Epic Games, Inc. All Rights Reserved.

#include "TP4ReseauCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "NetworkClockComponent.h"
#include "TP4GameplayPlayerController.h"
#include "TP4Reseau.h"
#include "Net/UnrealNetwork.h"

class ATP4GameplayPlayerController;

ATP4ReseauCharacter::ATP4ReseauCharacter()
{
	UE_LOG(LogTemp, Warning, TEXT("ATP4ReseauCharacter: Constructor"));
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

UNetworkClockComponent* ATP4ReseauCharacter::GetNetworkClock() const
{
	if (ATP4GameplayPlayerController* PC = Cast<ATP4GameplayPlayerController>(GetController()))
	{
		return PC->GetNetworkClock();
	}
	return nullptr;
}

bool ATP4ReseauCharacter::ServerConfirmShot_Validate(
	FVector_NetQuantize TraceStart, FVector_NetQuantizeNormal TraceDir,
	AActor* HitActor, double ShotTime)
{
	if (TraceDir.IsNearlyZero())
	{
		return false;
	}
	if (!HitActor)
	{
		return false;
	}
	return true;
}

void ATP4ReseauCharacter::ServerConfirmShot_Implementation(
	FVector_NetQuantize TraceStart, FVector_NetQuantizeNormal TraceDir,
	AActor* HitActor, double ShotTime)
{
	const float MaxStartOffset = 600.0f;
	if (FVector::Dist(TraceStart, GetActorLocation()) > MaxStartOffset)
	{
		UE_LOG(LogTemp, Warning, TEXT("Rewind: refuse - point de depart trop loin"));
		return;
	}
	
	const double Now = GetWorld()->GetTimeSeconds();

	// Cible valide et rembobinable
	UServerRewindableComponent* TargetComp = HitActor
		? HitActor->FindComponentByClass<UServerRewindableComponent>()
		: nullptr;

	if (!TargetComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("Rewind: refuse - cible non rembobinable"));
		return;
	}

	// ShotTime ni dans le futur (tolérance 100 ms) ni plus ancien que MaxRewindTime
	const double MaxFutureTolerance = 0.1;
	if (ShotTime > Now + MaxFutureTolerance)
	{
		UE_LOG(LogTemp, Warning, TEXT("Rewind: refuse - ShotTime dans le futur (%.1f ms)"),
			   (ShotTime - Now) * 1000.0);
		return;
	}

	if (Now - ShotTime > TargetComp->MaxRewindTime)
	{
		UE_LOG(LogTemp, Warning, TEXT("Rewind: refuse - ShotTime trop ancien (%.1f ms > %.1f ms)"),
			   (Now - ShotTime) * 1000.0, TargetComp->MaxRewindTime * 1000.0);
		return;
	}

	// Test rembobiné
	FHitResult Hit;
	const bool bHit = TargetComp->RewindAndTest(ShotTime, TraceStart, TraceDir, 10000.0f, Hit, this);

	// Confirmation : le premier objet touché doit être la capsule de la cible
	const bool bConfirmed = bHit && Hit.GetActor() == HitActor;

	if (TargetComp->bDrawRewindDebug)
	{
		UE_LOG(LogTemp, Log, TEXT("Rewind: %s - Now-ShotTime = %.1f ms"),
			   bConfirmed ? TEXT("CONFIRME") : TEXT("REFUSE"),
			   (Now - ShotTime) * 1000.0);
	}

	if (bConfirmed)
	{
		if (ATP4ReseauCharacter* TargetChar = Cast<ATP4ReseauCharacter>(HitActor))
		{
			TargetChar->HitsTaken++;
		}
	}
}

void ATP4ReseauCharacter::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATP4ReseauCharacter, HitsTaken);
}

void ATP4ReseauCharacter::OnRep_HitsTaken()
{
	// Mettre à jour un widget ou un affichage côté client
	UE_LOG(LogTemp, Log, TEXT("HitsTaken: %d"), HitsTaken);
}

void ATP4ReseauCharacter::OnFire(const FInputActionValue& Value)
{
	UE_LOG(LogTemp, Warning, TEXT("OnFire called"));
	// Point de départ et direction du tir
	FVector Start;
	FVector Dir;
	ECollisionChannel TraceChannel;

	if (HasAuthority())
	{
		// Hôte : on utilise la position du personnage et son forward
		Start = GetActorLocation() + FVector(0, 0, 64.0f);
		Dir = GetActorForwardVector();
		TraceChannel = ECC_Visibility;
	}
	else
	{
		// Client : on part de la caméra
		Start = FollowCamera->GetComponentLocation();
		Dir = FollowCamera->GetForwardVector();
		TraceChannel = ECC_Pawn;
	}

	const FVector End = Start + Dir * 10000.0f;

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, Params))
	{
		UE_LOG(LogTemp, Warning, TEXT("OnFire: line trace n'a rien touché"));
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("OnFire: HitActor = %s"), *GetNameSafe(Hit.GetActor()));
	
	AActor* HitActor = Hit.GetActor();
	if (!HitActor || !HitActor->FindComponentByClass<UServerRewindableComponent>())
	{
		return;
	}

	// ShotTime : Now pour l'hôte, GetServerWorldTime() - RTT/2 pour un client
	double ShotTime;
	if (HasAuthority())
	{
		ShotTime = GetWorld()->GetTimeSeconds();
	}
	else
	{
		const UNetworkClockComponent* Clock = GetNetworkClock();
		if (!Clock || !Clock->IsClockSynchronized())
		{
			return;
		}
		ShotTime = Clock->GetServerWorldTime() - Clock->GetRoundTripTime() * 0.5;
	}

	UE_LOG(LogTemp, Warning, TEXT("OnFire - Owner: %s, Instigator: %s, Controller: %s"),
	   *GetNameSafe(GetOwner()),
	   *GetNameSafe(GetInstigator()),
	   *GetNameSafe(GetController()));
	
	ServerConfirmShot(Start, Dir, HitActor, ShotTime);
}

void ATP4ReseauCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	UE_LOG(LogTemp, Warning, TEXT("ATP4ReseauCharacter: SetupPlayerInputComponent"));
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATP4ReseauCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ATP4ReseauCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ATP4ReseauCharacter::Look);
		
		if (FireAction)
		{
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &ATP4ReseauCharacter::OnFire);
		}
	}
	else
	{
		UE_LOG(LogTP4Reseau, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ATP4ReseauCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void ATP4ReseauCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void ATP4ReseauCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ATP4ReseauCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ATP4ReseauCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void ATP4ReseauCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}
