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

	const float MoveAlpha = FMath::Clamp(HorizontalSpeedCmPerSec / 210.0f, 0.0f, 1.8f);
	const float BreathX = FMath::Sin(PhaseTimeSec * 1.4f) * 0.25f;
	const float BreathZ = FMath::Sin(PhaseTimeSec * 2.1f) * 0.35f;

	const float GaitScale = bCrouched ? 0.55f : (bSprinting ? 1.45f : 1.0f);
	const float WalkX = FMath::Cos(PhaseTimeSec * 7.4f) * 1.15f * MoveAlpha * GaitScale;
	const float WalkZ = FMath::Abs(FMath::Sin(PhaseTimeSec * 7.4f)) * 1.65f * MoveAlpha * GaitScale;

	OutBobCm = FVector2D(BreathX + WalkX, BreathZ + WalkZ);
	OutRollDeg = FMath::Cos(PhaseTimeSec * 7.4f) * 0.45f * MoveAlpha * GaitScale;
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
	GaitPhaseSec += ClampedDt * (HorizontalSpeedCmPerSec > 20.0f ? (bSprinting ? 1.35f : 1.0f) : 0.45f);

	const FVector2D Impulse = bReduceHeadBob ? FVector2D::ZeroVector : FVector2D(-LookDeltaDeg.X * 1.85f, LookDeltaDeg.Y * 1.45f);
	FString IgnoredErr;
	StepLookSpring(LookSpring, ClampedDt, Impulse, SpringStiffness, SpringDamping, IgnoredErr);

	float RollDeg = 0.0f;
	ComputeGaitAndBreathBob(GaitPhaseSec, HorizontalSpeedCmPerSec, bCrouched, bSprinting, bReduceHeadBob, CurrentGaitOffsetCm, RollDeg);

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
		CachedCamera->SetRelativeLocation(FVector(0.0f, CurrentGaitOffsetCm.X * 0.45f, BaseZ + CurrentGaitOffsetCm.Y * 0.5f));

		// Activate SM6 barrel-warp M_SL_BodycamLens only while EvidenceCamAlpha > 0 (0.00ms when lowered)
		if (BodycamLensMID)
		{
			BodycamLensMID->SetScalarParameterValue(TEXT("CamWeight"), EvidenceCamAlpha);
			CachedCamera->AddOrUpdateBlendable(BodycamLensMID, EvidenceCamAlpha);
		}
		FPostProcessSettings& PP = CachedCamera->PostProcessSettings;
		PP.bOverride_FilmGrainIntensity = true;
		PP.FilmGrainIntensity = EvidenceCamAlpha * 0.55f;
		PP.bOverride_SceneFringeIntensity = true;
		PP.SceneFringeIntensity = EvidenceCamAlpha * 1.85f;
		PP.bOverride_VignetteIntensity = true;
		PP.VignetteIntensity = FMath::Lerp(0.45f, 0.85f, EvidenceCamAlpha);
		PP.bOverride_ColorGain = true;
		PP.ColorGain = FMath::Lerp(FVector4(1.0f, 1.0f, 1.0f, 1.0f), FVector4(0.86f, 1.04f, 0.94f, 1.0f), EvidenceCamAlpha);
		PP.bOverride_AutoExposureBias = true;
		PP.AutoExposureBias = FMath::Clamp(-0.35f + UserGammaOffset, -2.0f, 2.0f);
	}

	if (CachedFlashlight.IsValid())
	{
		const FRotator TargetFlashOffset(
			FMath::Clamp(-LookSpring.Value.Y * 0.9f, -6.0f, 6.0f),
			FMath::Clamp(-LookSpring.Value.X * 1.15f, -8.0f, 8.0f),
			RollDeg);
		const float FlashT = 1.0f - FMath::Exp(-FlashlightFollowRate * ClampedDt);
		CurrentFlashlightOffset = FMath::Lerp(CurrentFlashlightOffset, TargetFlashOffset, FlashT);
		CachedFlashlight->SetRelativeRotation(CurrentFlashlightOffset);
	}

	if (BodycamLensMID)
	{
		BodycamLensMID->SetScalarParameterValue(TEXT("CamWeight"), EvidenceCamAlpha);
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
