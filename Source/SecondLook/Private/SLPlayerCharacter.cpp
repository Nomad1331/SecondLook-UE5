#include "SLPlayerCharacter.h"
#include "SLDoorActor.h"
#include "SLGameMode.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

ASLPlayerCharacter::ASLPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(30.0f, 88.0f);
	GetCharacterMovement()->MaxWalkSpeed = 210.0f;
	GetCharacterMovement()->MaxWalkSpeedCrouched = 125.0f;
	GetCharacterMovement()->bCanWalkOffLedges = false;

	EyeCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("EyeCamera"));
	EyeCamera->SetupAttachment(GetCapsuleComponent());
	EyeCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 68.0f));
	EyeCamera->bUsePawnControlRotation = true;
	EyeCamera->FieldOfView = 84.0f;

	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(EyeCamera);
	Flashlight->SetRelativeLocation(FVector(14.0f, 10.0f, -10.0f));
	Flashlight->SetIntensity(8500.0f);
	Flashlight->SetAttenuationRadius(1850.0f);
	Flashlight->SetInnerConeAngle(14.0f);
	Flashlight->SetOuterConeAngle(32.0f);
	Flashlight->SetCastShadows(true);
	Flashlight->SetLightColor(FLinearColor(1.0f, 0.94f, 0.84f));
}

void ASLPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (Flashlight)
	{
		Flashlight->SetVisibility(bFlashlightOn);
	}
}

void ASLPlayerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (DefaultMappingContext)
				{
					Sub->AddMappingContext(DefaultMappingContext, 0);
				}
			}
		}
	}
}

void ASLPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction) EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASLPlayerCharacter::MoveInput);
		if (LookAction) EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASLPlayerCharacter::LookInput);
		if (SprintAction)
		{
			EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::StartSprint);
			EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &ASLPlayerCharacter::StopSprint);
		}
		if (CrouchAction) EIC->BindAction(CrouchAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::ToggleCrouchStealth);
		if (FlashlightAction) EIC->BindAction(FlashlightAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::ToggleFlashlight);
		if (InteractAction) EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::TriggerInteract);
		if (PauseAction) EIC->BindAction(PauseAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::TogglePauseMenu);
	}

	PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ASLPlayerCharacter::ToggleFlashlight);
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ASLPlayerCharacter::TriggerInteract);
	PlayerInputComponent->BindKey(EKeys::C, IE_Pressed, this, &ASLPlayerCharacter::ToggleCrouchStealth);
	PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &ASLPlayerCharacter::ToggleCrouchStealth);
	PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &ASLPlayerCharacter::StartSprint);
	PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &ASLPlayerCharacter::StopSprint);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ASLPlayerCharacter::OnRaiseCamPressed);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &ASLPlayerCharacter::OnRaiseCamReleased);
	PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASLPlayerCharacter::TogglePauseMenu);
}

void ASLPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsGameplayInputBlocked()) return;

	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		float Fwd = 0.0f, Right = 0.0f;
		if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up)) Fwd += 1.0f;
		if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down)) Fwd -= 1.0f;
		if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) Right += 1.0f;
		if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left)) Right -= 1.0f;
		if (!FMath::IsNearlyZero(Fwd) || !FMath::IsNearlyZero(Right))
		{
			MoveAxis(Fwd, Right);
		}

		float MX = 0.0f, MY = 0.0f;
		PC->GetInputMouseDelta(MX, MY);
		constexpr float Sens = 0.70f;
		if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
		{
			const float UserSens = GM->SaveState.Settings.MouseSensitivity;
			if (!FMath::IsNearlyZero(MX)) AddControllerYawInput(MX * UserSens);
			if (!FMath::IsNearlyZero(MY)) AddControllerPitchInput(-MY * UserSens);
		}
		else
		{
			if (!FMath::IsNearlyZero(MX)) AddControllerYawInput(MX * Sens);
			if (!FMath::IsNearlyZero(MY)) AddControllerPitchInput(-MY * Sens);
		}
	}
}

bool ASLPlayerCharacter::IsGameplayInputBlocked() const
{
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		return GM->bPauseMenuOpen;
	}
	return false;
}

void ASLPlayerCharacter::MoveInput(const FInputActionValue& Value)
{
	if (IsGameplayInputBlocked()) return;
	const FVector2D Axis = Value.Get<FVector2D>();
	MoveAxis(Axis.Y, Axis.X);
}

void ASLPlayerCharacter::LookInput(const FInputActionValue& Value)
{
	if (IsGameplayInputBlocked()) return;
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ASLPlayerCharacter::MoveAxis(float Forward, float Right)
{
	if (!Controller) return;
	const FRotator YawRot(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	if (!FMath::IsNearlyZero(Forward))
	{
		AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::X), Forward);
	}
	if (!FMath::IsNearlyZero(Right))
	{
		AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y), Right);
	}
}

void ASLPlayerCharacter::ToggleFlashlight()
{
	if (IsGameplayInputBlocked()) return;
	bFlashlightOn = !bFlashlightOn;
	if (Flashlight)
	{
		Flashlight->SetVisibility(bFlashlightOn);
	}
}

void ASLPlayerCharacter::ToggleCrouchStealth()
{
	if (IsGameplayInputBlocked()) return;
	bIsCrouchedStealth = !bIsCrouchedStealth;
	if (bIsCrouchedStealth)
	{
		bIsSprinting = false;
		GetCharacterMovement()->MaxWalkSpeed = 125.0f;
		GetCapsuleComponent()->SetCapsuleHalfHeight(54.0f);
		if (EyeCamera) EyeCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 38.0f));
	}
	else
	{
		GetCharacterMovement()->MaxWalkSpeed = 210.0f;
		GetCapsuleComponent()->SetCapsuleHalfHeight(88.0f);
		if (EyeCamera) EyeCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 68.0f));
	}
}

void ASLPlayerCharacter::StartSprint()
{
	if (IsGameplayInputBlocked()) return;
	if (bIsCrouchedStealth) ToggleCrouchStealth();
	bIsSprinting = true;
	GetCharacterMovement()->MaxWalkSpeed = 380.0f;
}

void ASLPlayerCharacter::StopSprint()
{
	bIsSprinting = false;
	if (!bIsCrouchedStealth)
	{
		GetCharacterMovement()->MaxWalkSpeed = 210.0f;
	}
}

void ASLPlayerCharacter::SetEvidenceCamRaised(bool bRaised)
{
	if (IsGameplayInputBlocked() && bRaised) return;
	bEvidenceCamRaised = bRaised;
}

void ASLPlayerCharacter::OnRaiseCamPressed() { SetEvidenceCamRaised(true); }
void ASLPlayerCharacter::OnRaiseCamReleased() { SetEvidenceCamRaised(false); }

void ASLPlayerCharacter::TogglePauseMenu()
{
	if (ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (!GM->bPauseMenuOpen && bEvidenceCamRaised)
		{
			bEvidenceCamRaised = false;
		}
		GM->SetPauseMenuOpen(!GM->bPauseMenuOpen);
	}
}

ASLDoorActor* ASLPlayerCharacter::FindFocusedDoor(float ReachCm) const
{
	if (!EyeCamera || !GetWorld()) return nullptr;
	const FVector Start = EyeCamera->GetComponentLocation();
	const FVector End = Start + EyeCamera->GetForwardVector() * FMath::Max(60.0f, ReachCm);

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return Cast<ASLDoorActor>(Hit.GetActor());
	}
	return nullptr;
}

void ASLPlayerCharacter::TriggerInteract()
{
	if (IsGameplayInputBlocked()) return;
	if (ASLDoorActor* Door = FindFocusedDoor(240.0f))
	{
		Door->ToggleDoor();
	}
}
