#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SLBodycamCameraComponent.generated.h"

class UCameraComponent;
class USpotLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLSpringDamperState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	FVector2D Value = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	FVector2D Velocity = FVector2D::ZeroVector;
};

/**
 * Unrecord-calibrated natural eye-view inertia, shoulder flashlight lag (~75ms),
 * Evidence Cam FOV/post-process blend, and CamOnly actor visibility toggling.
 */
UCLASS(ClassGroup = (SecondLook), meta = (BlueprintSpawnableComponent))
class SECONDLOOK_API USLBodycamCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USLBodycamCameraComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Camera")
	float BaseEyeFovDeg = 84.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Camera")
	float EvidenceCamFovDeg = 96.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Camera")
	float EvidenceCamBlendRate = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Camera")
	float SpringStiffness = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Camera")
	float SpringDamping = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Camera")
	float FlashlightFollowRate = 13.5f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	float EvidenceCamAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	bool bCamOnlyChannelActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	FVector2D CurrentGaitOffsetCm = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	FVector CurrentCameraOffsetCm = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	FRotator CurrentCameraOffsetRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	FRotator CurrentFlashlightOffset = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Camera")
	FSLSpringDamperState LookSpring;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BodycamLensMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodycamLensMID;

	void BindRig(UCameraComponent* InEyeCamera, USpotLightComponent* InFlashlight, UMaterialInterface* InLensMaterial = nullptr);

	void UpdateRig(
		float DeltaTime,
		const FVector2D& LookDeltaDeg,
		float HorizontalSpeedCmPerSec,
		bool bCrouched,
		bool bSprinting,
		bool bEvidenceCamRaised,
		bool bReduceHeadBob,
		float UserGammaOffset = 0.0f);

	/** Pure deterministic spring step for headless unit verification. */
	static bool StepLookSpring(
		FSLSpringDamperState& State,
		float DeltaTime,
		const FVector2D& InputImpulse,
		float Stiffness,
		float Damping,
		FString& OutError);

	static void ComputeGaitAndBreathBob(
		float PhaseTimeSec,
		float HorizontalSpeedCmPerSec,
		bool bCrouched,
		bool bSprinting,
		bool bReduceHeadBob,
		FVector2D& OutBobCm,
		float& OutRollDeg);

	static void ComputeHandheldPitchAndSway(
		float PhaseTimeSec,
		float HorizontalSpeedCmPerSec,
		bool bCrouched,
		bool bSprinting,
		bool bReduceHeadBob,
		float& OutStepPitchDeg,
		float& OutStepYawDeg,
		float& OutForwardCm);

	void RefreshCamOnlyActorsInWorld(bool bShowCamOnly);

private:
	float GaitPhaseSec = 0.0f;

	UPROPERTY(Transient)
	TWeakObjectPtr<UCameraComponent> CachedCamera;

	UPROPERTY(Transient)
	TWeakObjectPtr<USpotLightComponent> CachedFlashlight;
};
