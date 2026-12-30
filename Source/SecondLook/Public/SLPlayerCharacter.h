#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "SLPlayerCharacter.generated.h"

class UCameraComponent;
class USpotLightComponent;
class UInputMappingContext;
class UInputAction;
class ASLDoorActor;
class ASLEvidenceActor;
class USLBodycamCameraComponent;
class USLDvrRecorder;

/** First-person investigator pawn with inertial eye-view, on-demand Evidence Cam [RMB], and spatial audio. */
UCLASS()
class SECONDLOOK_API ASLPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASLPlayerCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Camera")
	TObjectPtr<UCameraComponent> EyeCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Camera")
	TObjectPtr<USLBodycamCameraComponent> BodycamCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|DVR")
	TObjectPtr<USLDvrRecorder> DvrRecorder;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Light")
	TObjectPtr<USpotLightComponent> Flashlight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> FlashlightAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> RaiseCamAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> DvrScrubAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SecondLook|Input")
	TObjectPtr<UInputAction> ScrubWheelAction;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|State")
	bool bFlashlightOn = true;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|State")
	bool bIsCrouchedStealth = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|State")
	bool bIsSprinting = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|State")
	bool bEvidenceCamRaised = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|State")
	bool bHasUsedSensorThisRun = false;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void ToggleFlashlight();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void ToggleCrouchStealth();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void ResetStance();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void StartSprint();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void StopSprint();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void SetEvidenceCamRaised(bool bRaised);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void SetDvrScrubActive(bool bActive);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void StepDvrScrub(int32 DeltaSlots);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void TogglePauseMenu();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Actions")
	void TriggerInteract();

	UFUNCTION(BlueprintPure, Category = "SecondLook|Actions")
	AActor* FindFocusedInteractable(float ReachCm = 240.0f) const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|Actions")
	ASLDoorActor* FindFocusedDoor(float ReachCm = 240.0f) const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|Actions")
	ASLEvidenceActor* FindFocusedEvidence(float ReachCm = 240.0f) const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|State")
	bool IsGameplayInputBlocked() const;

	/** Converts Mouse2D (+X right, +Y up) into yaw/pitch inputs compensating UE InputPitchScale polarity. */
	static FVector2D ComputeNormalizedLookDelta(const FVector2D& RawAxis, float UserSens, bool bInvertLookY, float LegacyPitchScale);

	void ApplyRawMouseLook(const FVector2D& RawAxis);

protected:
	void MoveInput(const FInputActionValue& Value);
	void LookInput(const FInputActionValue& Value);
	void OnRaiseCamPressed();
	void OnRaiseCamReleased();
	void OnDvrScrubPressed();
	void OnDvrScrubReleased();
	void ScrubWheelInput(const FInputActionValue& Value);

	void MoveAxis(float Forward, float Right);
	void TryLoadDefaultEnhancedInputAssets();

	FVector2D LastFrameLookDelta = FVector2D::ZeroVector;
	float FootstepTimerSec = 0.0f;
	float HeartbeatTimerSec = 0.0f;
	float DvrKeyRepeatCooldownSec = 0.0f;
	FString LastTrackedRoomId;
	bool bHasBoundEnhancedInput = false;
};
