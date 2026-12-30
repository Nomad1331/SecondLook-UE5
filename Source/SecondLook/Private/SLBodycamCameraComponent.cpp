#include "SLBodycamCameraComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

USLBodycamCameraComponent::USLBodycamCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void USLBodycamCameraComponent::BindRig(UCameraComponent* InEyeCamera, USpotLightComponent* InFlashlight, UMaterialInterface* InLensMaterial)
{
	CachedCamera = InEyeCamera;
	CachedFlashlight = InFlashlight;
	if (InLensMaterial)
	{
		BodycamLensMaterial = InLensMaterial;
	}
	if (CachedCamera.IsValid() && BodycamLensMaterial && !BodycamLensMID)
	{
		BodycamLensMID = UMaterialInstanceDynamic::Create(BodycamLensMaterial, this);
		if (BodycamLensMID)
		{
			BodycamLensMID->SetScalarParameterValue(TEXT("CamWeight"), 0.0f);
			CachedCamera->AddOrUpdateBlendable(BodycamLensMID, 0.0f);
		}
	}
}

bool USLBodycamCameraComponent::StepLookSpring(
	FSLSpringDamperState& State,
	float DeltaTime,
	const FVector2D& InputImpulse,
	float Stiffness,
	float Damping,
	FString& OutError)
{
	if (Stiffness <= 0.0f || !FMath::IsFinite(Stiffness))
	{
		OutError = TEXT("Spring stiffness must be positive and finite");
		return false;
	}
	if (Damping <= 0.0f || !FMath::IsFinite(Damping))
	{
		OutError = TEXT("Spring damping must be > 0 (damping <= 0 diverges infinitely)");
		return false;
	}

	const float ClampedDt = FMath::Clamp(DeltaTime, 0.0f, 0.033f);
	// Sub-step integration so 30 FPS and 144+ FPS remain numerically identical
	const int32 SubSteps = FMath::Max(1, FMath::CeilToInt(ClampedDt / 0.008f));
	const float SubDt = ClampedDt / static_cast<float>(SubSteps);

	State.Velocity += InputImpulse;
	for (int32 i = 0; i < SubSteps; ++i)
	{
		const FVector2D Force = (-Stiffness * State.Value) - (Damping * State.Velocity);
		State.Velocity += Force * SubDt;
		State.Value += State.Velocity * SubDt;
		State.Value.X = FMath::Clamp(State.Value.X, -8.0f, 8.0f);
		State.Value.Y = FMath::Clamp(State.Value.Y, -6.0f, 6.0f);
	}
	return true;
}

void USLBodycamCameraComponent::ComputeGaitAndBreathBob(
	float PhaseTimeSec,
	float HorizontalSpeedCmPerSec,
	bool bCrouched,
	bool bSprinting,
	bool bReduceHeadBob,
	FVector2D& OutBobCm,
	float& OutRollDeg)
{
	if (bReduceHeadBob)
	{
		OutBobCm = FVector2D::ZeroVector;
		OutRollDeg = 0.0f;
		return;
	}

	const float MoveAlpha = FMath::Clamp(HorizontalSpeedCmPerSec / 210.0f, 0.0f, 1.85f);
	// Alive chest-mount / natural head breathing + organic micro drift even while standing still
	const float BreathX = FMath::Sin(PhaseTimeSec * 1.35f) * 0.45f;
	const float BreathZ = FMath::Sin(PhaseTimeSec * 2.15f) * 0.65f;
	const float BreathRoll = FMath::Sin(PhaseTimeSec * 1.15f) * 0.35f;

	// Heavy grounded step cadence + asymmetrical shoulder sway (Unrecord / Bodycam physical feel)
	const float GaitScale = bCrouched ? 0.62f : (bSprinting ? 1.55f : 1.0f);
	const float Freq = bSprinting ? 9.6f : (bCrouched ? 5.6f : 7.4f);
	const float WalkX = FMath::Cos(PhaseTimeSec * Freq) * 2.35f * MoveAlpha * GaitScale;
	const float RawSin = FMath::Sin(PhaseTimeSec * Freq);
	const float HeelStrike = -FMath::Pow(FMath::Abs(RawSin), 1.45f) * 3.15f * MoveAlpha * GaitScale;
	const float WalkZ = (1.1f * MoveAlpha * GaitScale) + HeelStrike;

	OutBobCm = FVector2D(BreathX + WalkX, BreathZ + WalkZ);
	OutRollDeg = BreathRoll + FMath::Cos(PhaseTimeSec * Freq) * 1.65f * MoveAlpha * GaitScale;
}

void USLBodycamCameraComponent::ComputeHandheldPitchAndSway(
	float PhaseTimeSec,
	float HorizontalSpeedCmPerSec,
	bool bCrouched,
	bool bSprinting,
	bool bReduceHeadBob,
	float& OutStepPitchDeg,
	float& OutStepYawDeg,
	float& OutForwardCm)
{
	if (bReduceHeadBob)
	{
		OutStepPitchDeg = 0.0f;
		OutStepYawDeg = 0.0f;
		OutForwardCm = 0.0f;
		return;
	}

	const float MoveAlpha = FMath::Clamp(HorizontalSpeedCmPerSec / 210.0f, 0.0f, 1.85f);
	const float GaitScale = bCrouched ? 0.60f : (bSprinting ? 1.50f : 1.0f);
	const float Freq = bSprinting ? 9.6f : (bCrouched ? 5.6f : 7.4f);

	const float BreathPitch = FMath::Sin(PhaseTimeSec * 2.0f) * 0.42f;
	const float BreathYaw = FMath::Cos(PhaseTimeSec * 1.25f) * 0.28f;
	const float StepPitch = FMath::Cos(PhaseTimeSec * Freq * 2.0f) * 0.95f * MoveAlpha * GaitScale;
	const float StepYaw = FMath::Sin(PhaseTimeSec * Freq) * 0.65f * MoveAlpha * GaitScale;

	OutStepPitchDeg = BreathPitch + StepPitch;
	OutStepYawDeg = BreathYaw + StepYaw;
	OutForwardCm = FMath::Sin(PhaseTimeSec * Freq * 2.0f) * 1.10f * MoveAlpha * GaitScale;
}

void USLBodycamCameraComponent::UpdateRig(
	float DeltaTime,
	const FVector2D& LookDeltaDeg,
	float HorizontalSpeedCmPerSec,
	bool bCrouched,
	bool bSprinting,
	bool bEvidenceCamRaised,
	bool bReduceHeadBob,
	float UserGammaOffset)
{
	const float ClampedDt = FMath::Clamp(DeltaTime, 0.0f, 0.05f);
	GaitPhaseSec += ClampedDt * (HorizontalSpeedCmPerSec > 20.0f ? (bSprinting ? 1.28f : 1.0f) : 0.60f);

	const FVector2D Impulse = bReduceHeadBob ? FVector2D::ZeroVector : FVector2D(-LookDeltaDeg.X * 2.15f, LookDeltaDeg.Y * 1.75f);
	FString IgnoredErr;
	StepLookSpring(LookSpring, ClampedDt, Impulse, SpringStiffness, SpringDamping, IgnoredErr);

	float RollDeg = 0.0f;
	ComputeGaitAndBreathBob(GaitPhaseSec, HorizontalSpeedCmPerSec, bCrouched, bSprinting, bReduceHeadBob, CurrentGaitOffsetCm, RollDeg);

	float StepPitchDeg = 0.0f, StepYawDeg = 0.0f, StepForwardCm = 0.0f;
	ComputeHandheldPitchAndSway(GaitPhaseSec, HorizontalSpeedCmPerSec, bCrouched, bSprinting, bReduceHeadBob, StepPitchDeg, StepYawDeg, StepForwardCm);

	if (bReduceHeadBob)
	{
		CurrentCameraOffsetCm = FVector::ZeroVector;
		CurrentCameraOffsetRot = FRotator::ZeroRotator;
	}
	else
	{
		const float TurnBankRoll = FMath::Clamp(-LookSpring.Value.X * 0.65f, -3.5f, 3.5f);
		const float SpringPitchLag = FMath::Clamp(LookSpring.Value.Y * 0.55f, -3.5f, 3.5f);
		const float SpringYawLag = FMath::Clamp(-LookSpring.Value.X * 0.72f, -4.5f, 4.5f);
		CurrentCameraOffsetCm = FVector(StepForwardCm, CurrentGaitOffsetCm.X, CurrentGaitOffsetCm.Y);
		CurrentCameraOffsetRot = FRotator(StepPitchDeg + SpringPitchLag, StepYawDeg + SpringYawLag, RollDeg + TurnBankRoll);
	}

	// Smooth exponential Evidence Cam alpha blend (~0.16s response, framerate independent)
	const float TargetAlpha = bEvidenceCamRaised ? 1.0f : 0.0f;
	const float BlendT = 1.0f - FMath::Exp(-EvidenceCamBlendRate * ClampedDt);
	EvidenceCamAlpha = FMath::Lerp(EvidenceCamAlpha, TargetAlpha, BlendT);
	if (FMath::IsNearlyEqual(EvidenceCamAlpha, TargetAlpha, 0.002f))
	{
		EvidenceCamAlpha = TargetAlpha;
	}

	const bool bNextCamOnly = (EvidenceCamAlpha >= 0.45f);
	if (bNextCamOnly != bCamOnlyChannelActive)
	{
		RefreshCamOnlyActorsInWorld(bNextCamOnly);
	}

	if (CachedCamera.IsValid())
	{
		const float TargetFov = FMath::Lerp(BaseEyeFovDeg, EvidenceCamFovDeg, EvidenceCamAlpha);
		CachedCamera->SetFieldOfView(TargetFov);
		const float BaseZ = bCrouched ? 38.0f : 68.0f;
		CachedCamera->SetRelativeLocation(FVector(CurrentCameraOffsetCm.X, CurrentCameraOffsetCm.Y, BaseZ + CurrentCameraOffsetCm.Z));

		// Activate SM6 barrel-warp M_SL_BodycamLens cleanly (permanent subtle CMOS baseline + full Evidence Cam sensor readout)
		const float LensWeight = FMath::Max(0.28f, EvidenceCamAlpha);
		if (BodycamLensMID)
		{
			BodycamLensMID->SetScalarParameterValue(TEXT("CamWeight"), LensWeight);
			CachedCamera->AddOrUpdateBlendable(BodycamLensMID, LensWeight);
		}
		FPostProcessSettings& PP = CachedCamera->PostProcessSettings;
		PP.bOverride_FilmGrainIntensity = true;
		PP.FilmGrainIntensity = FMath::Lerp(0.32f, 0.65f, EvidenceCamAlpha);
		PP.bOverride_SceneFringeIntensity = true;
		PP.SceneFringeIntensity = FMath::Lerp(0.55f, 1.85f, EvidenceCamAlpha);
		PP.bOverride_VignetteIntensity = true;
		PP.VignetteIntensity = FMath::Lerp(0.52f, 0.85f, EvidenceCamAlpha);
		PP.bOverride_ColorGain = true;
		PP.ColorGain = FMath::Lerp(FVector4(0.96f, 0.99f, 0.97f, 1.0f), FVector4(0.86f, 1.04f, 0.94f, 1.0f), EvidenceCamAlpha);
		PP.bOverride_AutoExposureBias = true;
		PP.AutoExposureBias = FMath::Clamp(-0.15f + UserGammaOffset, -2.0f, 2.0f);
	}

	if (CachedFlashlight.IsValid())
	{
		const FRotator TargetFlashOffset(
			FMath::Clamp(-LookSpring.Value.Y * 1.10f + StepPitchDeg * 0.65f, -7.5f, 7.5f),
			FMath::Clamp(-LookSpring.Value.X * 1.35f + StepYawDeg * 0.85f, -10.0f, 10.0f),
			RollDeg * 0.75f);
		const float FlashT = 1.0f - FMath::Exp(-FlashlightFollowRate * ClampedDt);
		CurrentFlashlightOffset = FMath::Lerp(CurrentFlashlightOffset, TargetFlashOffset, FlashT);
		CachedFlashlight->SetRelativeRotation(CurrentFlashlightOffset);
	}

	if (BodycamLensMID)
	{
		BodycamLensMID->SetScalarParameterValue(TEXT("CamWeight"), FMath::Max(0.28f, EvidenceCamAlpha));
	}
}

void USLBodycamCameraComponent::RefreshCamOnlyActorsInWorld(bool bShowCamOnly)
{
	bCamOnlyChannelActive = bShowCamOnly;
	UWorld* World = GetWorld();
	if (!World) return;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor && Actor->Tags.Contains(TEXT("SL_CamOnly")))
		{
			Actor->SetActorHiddenInGame(!bCamOnlyChannelActive);
		}
	}
}
