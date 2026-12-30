#include "SLPlayerCharacter.h"
#include "SLAudioEngine.h"
#include "SLBodycamCameraComponent.h"
#include "SLDoorActor.h"
#include "SLDvrRecorder.h"
#include "SLEvidenceActor.h"
#include "SLGameMode.h"
#include "SLHouseLayout.h"
#include "SLInvestigationDirector.h"
#include "SLMimicStalker.h"
#include "SLPerceptionDirector.h"
#include "EngineUtils.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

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
	// Drive EyeCamera relative pitch/yaw/roll cleanly after Controller rotation so Bodycam inertia & step roll apply
	EyeCamera->bUsePawnControlRotation = false;
	EyeCamera->FieldOfView = 88.0f;

	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(EyeCamera);
	Flashlight->SetRelativeLocation(FVector(14.0f, 10.0f, -10.0f));
	Flashlight->SetIntensity(14500.0f);
	Flashlight->SetAttenuationRadius(1950.0f);
	Flashlight->SetInnerConeAngle(15.0f);
	Flashlight->SetOuterConeAngle(46.0f);
	Flashlight->SetCastShadows(true);
	// Neutral cool-white LED flashlight beam matching raw found-footage / bodycam references
	Flashlight->SetLightColor(FLinearColor(0.91f, 0.94f, 0.90f));

	BodycamCamera = CreateDefaultSubobject<USLBodycamCameraComponent>(TEXT("BodycamCamera"));
	DvrRecorder = CreateDefaultSubobject<USLDvrRecorder>(TEXT("DvrRecorder"));
}

void ASLPlayerCharacter::TryLoadDefaultEnhancedInputAssets()
{
	if (!DefaultMappingContext) DefaultMappingContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_SL_Default.IMC_SL_Default"));
	if (!MoveAction) MoveAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_Move.IA_SL_Move"));
	if (!LookAction) LookAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_Look.IA_SL_Look"));
	if (!SprintAction) SprintAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_Sprint.IA_SL_Sprint"));
	if (!CrouchAction) CrouchAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_Crouch.IA_SL_Crouch"));
	if (!FlashlightAction) FlashlightAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_Flashlight.IA_SL_Flashlight"));
	if (!InteractAction) InteractAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_Interact.IA_SL_Interact"));
	if (!RaiseCamAction) RaiseCamAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_RaiseCam.IA_SL_RaiseCam"));
	if (!PauseAction) PauseAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_Pause.IA_SL_Pause"));
	if (!DvrScrubAction) DvrScrubAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_DvrScrub.IA_SL_DvrScrub"));
	if (!ScrubWheelAction) ScrubWheelAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_SL_ScrubWheel.IA_SL_ScrubWheel"));
}

void ASLPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (GM->bIsMainMenu)
		{
			bFlashlightOn = false;
		}
	}
	if (Flashlight)
	{
		Flashlight->SetVisibility(bFlashlightOn);
	}
	if (BodycamCamera)
	{
		UMaterialInterface* LensMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SL_BodycamLens.M_SL_BodycamLens"));
		BodycamCamera->BindRig(EyeCamera, Flashlight, LensMat);
		BodycamCamera->RefreshCamOnlyActorsInWorld(bEvidenceCamRaised);
	}
	if (DvrRecorder)
	{
		DvrRecorder->BindCaptureRig(EyeCamera);
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
		{
			Audio->StartHouseAmbience(GetWorld());
		}
	}

	if ((FParse::Param(FCommandLine::Get(), TEXT("SLMirrorBench")) || FParse::Param(FCommandLine::Get(), TEXT("SLMirrorDvrBench"))) && GetWorld())
	{
		SetActorLocation(FVector(360.0f, 390.0f, 412.0f), false, nullptr, ETeleportType::TeleportPhysics);
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->SetControlRotation(FRotator(1.0f, 90.0f, 0.0f));
		}
		for (TActorIterator<ASLDoorActor> It(GetWorld()); It; ++It)
		{
			if (ASLDoorActor* Door = *It)
			{
				if (Door->DoorId == TEXT("D_HallB_Bathroom"))
				{
					Door->SetDoorOpenFraction(0.88f, true);
				}
			}
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("SLMirrorDvrBench")) && DvrRecorder)
		{
			DvrRecorder->CaptureNextSlot(0.5f, FVector(360.0f, 390.0f, 480.0f), FRotator(1.0f, 90.0f, 0.0f), true);
			SetDvrScrubActive(true);
		}
	}
}

void ASLPlayerCharacter::PawnClientRestart()
{
	TryLoadDefaultEnhancedInputAssets();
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
	TryLoadDefaultEnhancedInputAssets();
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	bHasBoundEnhancedInput = false;
	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction && LookAction && DefaultMappingContext)
		{
			EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASLPlayerCharacter::MoveInput);
			EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASLPlayerCharacter::LookInput);
			bHasBoundEnhancedInput = true;
		}
		if (SprintAction)
		{
			EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::StartSprint);
			EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &ASLPlayerCharacter::StopSprint);
		}
		if (CrouchAction) EIC->BindAction(CrouchAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::ToggleCrouchStealth);
		if (FlashlightAction) EIC->BindAction(FlashlightAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::ToggleFlashlight);
		if (InteractAction) EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::TriggerInteract);
		if (RaiseCamAction)
		{
			EIC->BindAction(RaiseCamAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::OnRaiseCamPressed);
			EIC->BindAction(RaiseCamAction, ETriggerEvent::Completed, this, &ASLPlayerCharacter::OnRaiseCamReleased);
		}
		if (PauseAction) EIC->BindAction(PauseAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::TogglePauseMenu);
		if (DvrScrubAction)
		{
			EIC->BindAction(DvrScrubAction, ETriggerEvent::Started, this, &ASLPlayerCharacter::OnDvrScrubPressed);
			EIC->BindAction(DvrScrubAction, ETriggerEvent::Completed, this, &ASLPlayerCharacter::OnDvrScrubReleased);
		}
		if (ScrubWheelAction) EIC->BindAction(ScrubWheelAction, ETriggerEvent::Triggered, this, &ASLPlayerCharacter::ScrubWheelInput);
	}

	if (!DvrScrubAction)
	{
		PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &ASLPlayerCharacter::OnDvrScrubPressed);
		PlayerInputComponent->BindKey(EKeys::R, IE_Released, this, &ASLPlayerCharacter::OnDvrScrubReleased);
	}
	// Bind raw action keys only when corresponding EnhancedInput action assets are unavailable (prevents double-firing)
	if (!FlashlightAction) PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ASLPlayerCharacter::ToggleFlashlight);
	if (!InteractAction) PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ASLPlayerCharacter::TriggerInteract);
	if (!CrouchAction)
	{
		PlayerInputComponent->BindKey(EKeys::C, IE_Pressed, this, &ASLPlayerCharacter::ToggleCrouchStealth);
		PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &ASLPlayerCharacter::ToggleCrouchStealth);
	}
	if (!SprintAction)
	{
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &ASLPlayerCharacter::StartSprint);
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &ASLPlayerCharacter::StopSprint);
	}
	if (!RaiseCamAction)
	{
		PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ASLPlayerCharacter::OnRaiseCamPressed);
		PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &ASLPlayerCharacter::OnRaiseCamReleased);
	}
	if (!PauseAction) PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASLPlayerCharacter::TogglePauseMenu);
}

void ASLPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	const bool bPaused = GM && GM->IsMenuOverlayActive();
	const bool bReduceBob = GM && GM->SaveState.Settings.bReduceHeadBob;
	const float UserSens = GM ? GM->SaveState.Settings.MouseSensitivity : 0.70f;
	DvrKeyRepeatCooldownSec = FMath::Max(0.0f, DvrKeyRepeatCooldownSec - DeltaTime);

	if (!bPaused && !bHasBoundEnhancedInput)
	{
		if (const APlayerController* PC = Cast<APlayerController>(Controller))
		{
			if (PC->WasInputKeyJustPressed(EKeys::R)) SetDvrScrubActive(true);
			else if (PC->WasInputKeyJustReleased(EKeys::R)) SetDvrScrubActive(false);

			float Fwd = 0.0f, Right = 0.0f;
			if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up)) Fwd += 1.0f;
			if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down)) Fwd -= 1.0f;
			if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) Right += 1.0f;
			if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left)) Right -= 1.0f;
			if (DvrRecorder && DvrRecorder->bIsScrubbing)
			{
				if (!FMath::IsNearlyZero(Right) && DvrKeyRepeatCooldownSec <= 0.0f)
				{
					StepDvrScrub(Right > 0.0f ? 1 : -1);
					DvrKeyRepeatCooldownSec = 0.14f;
				}
			}
			else if (!FMath::IsNearlyZero(Fwd) || !FMath::IsNearlyZero(Right))
			{
				MoveAxis(Fwd, Right);
			}

			float MX = 0.0f, MY = 0.0f;
			PC->GetInputMouseDelta(MX, MY);
			if (!FMath::IsNearlyZero(MX) || !FMath::IsNearlyZero(MY))
			{
				ApplyRawMouseLook(FVector2D(MX, MY));
			}
		}
	}

	const float HorizSpeed = GetVelocity().Size2D();
	if (BodycamCamera)
	{
		const float GammaBias = GM ? GM->SaveState.Settings.GammaOffset : 0.0f;
		BodycamCamera->UpdateRig(
			DeltaTime,
			bPaused ? FVector2D::ZeroVector : LastFrameLookDelta,
			bPaused ? 0.0f : HorizSpeed,
			bIsCrouchedStealth,
			bIsSprinting,
			bEvidenceCamRaised,
			bReduceBob,
			GammaBias);
	}
	if (EyeCamera)
	{
		float ControlPitchDeg = 0.0f;
		if (const AController* Ctrl = GetController())
		{
			ControlPitchDeg = FRotator::NormalizeAxis(Ctrl->GetControlRotation().Pitch);
		}
		const FRotator BodyOffset = (!bPaused && BodycamCamera) ? BodycamCamera->CurrentCameraOffsetRot : FRotator::ZeroRotator;
		EyeCamera->SetRelativeRotation(FRotator(
			FMath::Clamp(ControlPitchDeg + BodyOffset.Pitch, -84.0f, 84.0f),
			BodyOffset.Yaw,
			BodyOffset.Roll));
	}
	LastFrameLookDelta = FVector2D::ZeroVector;

	if (!bPaused && EyeCamera && GetWorld())
	{
		if (DvrRecorder)
		{
			DvrRecorder->TickRecorder(DeltaTime, GetWorld()->GetTimeSeconds());
		}
		if (USLPerceptionDirector* Director = GetWorld()->GetSubsystem<USLPerceptionDirector>())
		{
			Director->TickDirector(DeltaTime, EyeCamera->GetComponentLocation(), EyeCamera->GetForwardVector(), this, true);
		}
		if (USLInvestigationDirector* Campaign = GetWorld()->GetSubsystem<USLInvestigationDirector>())
		{
			Campaign->TickNoteTimer(DeltaTime);
		}
		// Subtle proximity heartbeat cue when Mimic stalks within 480cm without turning HUD into a radar
		float NearestStalkerDist = BIG_NUMBER;
		FVector NearestStalkerLoc = FVector::ZeroVector;
		for (TActorIterator<ASLMimicStalker> It(GetWorld()); It; ++It)
		{
			if (const ASLMimicStalker* Stalker = *It)
			{
				const float D = FVector::Dist(GetActorLocation(), Stalker->GetActorLocation());
				if (D < NearestStalkerDist)
				{
					NearestStalkerDist = D;
					NearestStalkerLoc = Stalker->GetActorLocation();
				}
			}
		}
		if (NearestStalkerDist <= 480.0f)
		{
			HeartbeatTimerSec -= DeltaTime;
			if (HeartbeatTimerSec <= 0.0f)
			{
				const float Alpha = FMath::Clamp(NearestStalkerDist / 480.0f, 0.0f, 1.0f);
				HeartbeatTimerSec = FMath::Lerp(0.45f, 1.05f, Alpha);
				if (UGameInstance* GI = GetGameInstance())
				{
					if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
					{
						Audio->PlaySpatialCue(GetWorld(), ESLProceduralSfx::HeartbeatPulse, NearestStalkerLoc, EyeCamera->GetComponentLocation(), 0.72f);
					}
				}
			}
		}
		else
		{
			HeartbeatTimerSec = 0.0f;
		}
		if (ASLGameMode* MutableGM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
		{
			if (!bFlashlightOn)
			{
				MutableGM->SaveState.HabitProfile.DarknessWaitSec += DeltaTime;
			}
			const FString RoomId = FSLHouseLayout::FindRoomContainingPoint(FSLHouseLayout::GetDefaultHouseSpec(), GetActorLocation());
			if (!RoomId.IsEmpty() && RoomId != LastTrackedRoomId)
			{
				if (RoomId == TEXT("Closet"))
				{
					++MutableGM->SaveState.HabitProfile.ClosetHideCount;
				}
				else if (!LastTrackedRoomId.IsEmpty() && (RoomId == TEXT("Foyer") || RoomId == TEXT("HallwayA")))
				{
					++MutableGM->SaveState.HabitProfile.BacktrackCount;
				}
				LastTrackedRoomId = RoomId;
			}
		}
	}

	// Cadenced spatial footstep cues while moving on house floorboards
	if (!bPaused && HorizSpeed > 45.0f)
	{
		const float Cadence = bIsSprinting ? 0.34f : (bIsCrouchedStealth ? 0.65f : 0.48f);
		FootstepTimerSec += DeltaTime;
		if (FootstepTimerSec >= Cadence)
		{
			FootstepTimerSec = 0.0f;
			if (UGameInstance* GI = GetGameInstance())
			{
				if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
				{
					const FVector EyePos = EyeCamera ? EyeCamera->GetComponentLocation() : GetActorLocation();
					Audio->PlaySpatialCue(GetWorld(), ESLProceduralSfx::FootstepWood, GetActorLocation(), EyePos, bIsCrouchedStealth ? 0.32f : 0.68f);
				}
			}
		}
	}
	else
	{
		FootstepTimerSec = 0.0f;
	}
}

bool ASLPlayerCharacter::IsGameplayInputBlocked() const
{
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		return GM->IsMenuOverlayActive();
	}
	return false;
}

void ASLPlayerCharacter::MoveInput(const FInputActionValue& Value)
{
	if (IsGameplayInputBlocked()) return;
	const FVector2D Axis = Value.Get<FVector2D>();
	if (DvrRecorder && DvrRecorder->bIsScrubbing)
	{
		if (FMath::Abs(Axis.X) > 0.25f && DvrKeyRepeatCooldownSec <= 0.0f)
		{
			StepDvrScrub(Axis.X > 0.0f ? 1 : -1);
			DvrKeyRepeatCooldownSec = 0.14f;
		}
		return;
	}
	MoveAxis(Axis.Y, Axis.X);
}

FVector2D ASLPlayerCharacter::ComputeNormalizedLookDelta(const FVector2D& RawAxis, float UserSens, bool bInvertLookY, float LegacyPitchScale)
{
	// UE PlayerController::AddPitchInput multiplies by InputPitchScale_DEPRECATED (-2.5 by default).
	// Negating RawAxis.Y when LegacyPitchScale < 0 ensures Mouse Up (+Y) always yields positive Pitch (Look Up) unless bInvertLookY is enabled.
	const float PitchSignCompensation = (LegacyPitchScale < 0.0f) ? -1.0f : 1.0f;
	const float InvertSign = bInvertLookY ? -1.0f : 1.0f;
	return FVector2D(RawAxis.X * UserSens, RawAxis.Y * UserSens * PitchSignCompensation * InvertSign);
}

void ASLPlayerCharacter::ApplyRawMouseLook(const FVector2D& RawAxis)
{
	const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	const float UserSens = GM ? GM->SaveState.Settings.MouseSensitivity : 0.70f;
	const bool bInvertY = GM && GM->SaveState.Settings.bInvertLookY;
	const UInputSettings* InputCfg = GetDefault<UInputSettings>();
	const APlayerController* PC = Cast<APlayerController>(GetController());
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	const float LegacyPitchScale = (InputCfg && InputCfg->bEnableLegacyInputScales && PC) ? PC->GetDeprecatedInputPitchScale() : 1.0f;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS

	const FVector2D Delta = ComputeNormalizedLookDelta(RawAxis, UserSens, bInvertY, LegacyPitchScale);
	AddControllerYawInput(Delta.X);
	AddControllerPitchInput(Delta.Y);
	LastFrameLookDelta += FVector2D(Delta.X, RawAxis.Y * UserSens * (bInvertY ? -1.0f : 1.0f));
}

void ASLPlayerCharacter::LookInput(const FInputActionValue& Value)
{
	if (IsGameplayInputBlocked()) return;
	ApplyRawMouseLook(Value.Get<FVector2D>());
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
	if (UGameInstance* GI = GetGameInstance())
	{
		if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
		{
			const FVector EyePos = EyeCamera ? EyeCamera->GetComponentLocation() : GetActorLocation();
			Audio->PlaySpatialCue(GetWorld(), ESLProceduralSfx::FlashlightClick, EyePos, EyePos, 0.75f);
		}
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
		ResetStance();
	}
}

void ASLPlayerCharacter::ResetStance()
{
	bIsCrouchedStealth = false;
	bIsSprinting = false;
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->MaxWalkSpeed = 210.0f;
	}
	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->SetCapsuleHalfHeight(88.0f);
	}
	if (EyeCamera)
	{
		EyeCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 68.0f));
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
	if (bRaised)
	{
		bHasUsedSensorThisRun = true;
	}
	if (!bRaised && BodycamCamera && IsGameplayInputBlocked())
	{
		BodycamCamera->RefreshCamOnlyActorsInWorld(false);
	}
}

void ASLPlayerCharacter::OnRaiseCamPressed() { SetEvidenceCamRaised(true); }
void ASLPlayerCharacter::OnRaiseCamReleased() { SetEvidenceCamRaised(false); }

void ASLPlayerCharacter::SetDvrScrubActive(bool bActive)
{
	if (IsGameplayInputBlocked() && bActive) return;
	if (!DvrRecorder) return;
	const bool bPrev = DvrRecorder->bIsScrubbing;
	DvrRecorder->SetScrubActive(bActive);
	if (bActive)
	{
		bHasUsedSensorThisRun = true;
	}
	if (bActive && !bPrev && GetWorld())
	{
		if (ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
		{
			++GM->SaveState.HabitProfile.PlaybackScrubCount;
		}
	}
}

void ASLPlayerCharacter::StepDvrScrub(int32 DeltaSlots)
{
	if (IsGameplayInputBlocked() || !DvrRecorder || !DvrRecorder->bIsScrubbing) return;
	DvrRecorder->StepScrubOffset(DeltaSlots);
}

void ASLPlayerCharacter::OnDvrScrubPressed() { SetDvrScrubActive(true); }
void ASLPlayerCharacter::OnDvrScrubReleased() { SetDvrScrubActive(false); }

void ASLPlayerCharacter::ScrubWheelInput(const FInputActionValue& Value)
{
	const float Axis = Value.Get<float>();
	if (!FMath::IsNearlyZero(Axis))
	{
		StepDvrScrub(Axis > 0.0f ? 1 : -1);
	}
}

void ASLPlayerCharacter::TogglePauseMenu()
{
	if (ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (GM->bIsMainMenu)
		{
			if (GM->bShowControlsOverlay)
			{
				GM->bShowControlsOverlay = false;
			}
			return;
		}
		if (const UWorld* W = GetWorld())
		{
			if (const USLInvestigationDirector* Campaign = W->GetSubsystem<USLInvestigationDirector>())
			{
				if (Campaign->ActiveEnding != ESLGameEnding::None)
				{
					return;
				}
			}
		}
		if (!GM->bPauseMenuOpen && bEvidenceCamRaised)
		{
			SetEvidenceCamRaised(false);
		}
		if (!GM->bPauseMenuOpen && DvrRecorder && DvrRecorder->bIsScrubbing)
		{
			SetDvrScrubActive(false);
		}
		GM->SetPauseMenuOpen(!GM->bPauseMenuOpen);
	}
}

AActor* ASLPlayerCharacter::FindFocusedInteractable(float ReachCm) const
{
	if (!EyeCamera || !GetWorld()) return nullptr;
	const FVector Start = EyeCamera->GetComponentLocation();
	const FVector End = Start + EyeCamera->GetForwardVector() * FMath::Max(60.0f, ReachCm);

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return Hit.GetActor();
	}
	return nullptr;
}

ASLDoorActor* ASLPlayerCharacter::FindFocusedDoor(float ReachCm) const
{
	return Cast<ASLDoorActor>(FindFocusedInteractable(ReachCm));
}

ASLEvidenceActor* ASLPlayerCharacter::FindFocusedEvidence(float ReachCm) const
{
	return Cast<ASLEvidenceActor>(FindFocusedInteractable(ReachCm));
}

void ASLPlayerCharacter::TriggerInteract()
{
	if (IsGameplayInputBlocked()) return;

	if (ASLEvidenceActor* Evidence = FindFocusedEvidence(240.0f))
	{
		FString Feedback;
		Evidence->InteractCollect(this, Feedback);
		return;
	}

	if (ASLDoorActor* Door = FindFocusedDoor(240.0f))
	{
		USLInvestigationDirector* Campaign = GetWorld() ? GetWorld()->GetSubsystem<USLInvestigationDirector>() : nullptr;
		if (Campaign && (Door->DoorId == TEXT("Front_FalseExit") || Door->DoorId == TEXT("Door_True_BasementExit") || Door->DoorId == TEXT("True_BasementExit")))
		{
			FString ExitMsg;
			const ESLGameEnding Outcome = Campaign->TryAttemptExit(Door->DoorId, ExitMsg);
			if (Outcome != ESLGameEnding::None)
			{
				if (UGameInstance* GI = GetGameInstance())
				{
					if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
					{
						const FVector EyePos = EyeCamera ? EyeCamera->GetComponentLocation() : GetActorLocation();
						Audio->PlaySpatialCue(GetWorld(), Outcome == ESLGameEnding::Deceived_Loop ? ESLProceduralSfx::FloorboardCreak : ESLProceduralSfx::UiTick,
							Door->GetActorLocation(), EyePos, 0.90f);
					}
				}
				return;
			}
			Campaign->ActiveNoteTitle = Door->DoorId.IsEmpty() ? TEXT("SEALED DOOR") : Door->DoorId;
			Campaign->ActiveNoteBody = ExitMsg;
			Campaign->NoteDisplayTimerSec = 4.0f;
		}

		if (Door->ToggleDoor())
		{
			if (UGameInstance* GI = GetGameInstance())
			{
				if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
				{
					const FVector EyePos = EyeCamera ? EyeCamera->GetComponentLocation() : GetActorLocation();
					Audio->PlaySpatialCue(GetWorld(), ESLProceduralSfx::DoorCreak, Door->GetActorLocation(), EyePos, 0.85f);
				}
			}
		}
	}
}
