#include "SLLyingMirror.h"
#include "SecondLook.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

ASLLyingMirror::ASLLyingMirror()
{
	PrimaryActorTick.bCanEverTick = true;

	MirrorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("MirrorRoot"));
	SetRootComponent(MirrorRoot);

	MirrorSurfaceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MirrorSurfaceMesh"));
	MirrorSurfaceMesh->SetupAttachment(MirrorRoot);
	MirrorSurfaceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MirrorSurfaceMesh->SetRelativeRotation(FRotator::ZeroRotator);

	MirrorCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("MirrorCapture"));
	MirrorCapture->SetupAttachment(MirrorRoot);
	MirrorCapture->SetRelativeLocation(FVector(10.0f, 0.0f, 0.0f));
	MirrorCapture->bCaptureEveryFrame = false;
	MirrorCapture->bCaptureOnMovement = false;
	MirrorCapture->bAlwaysPersistRenderingState = true;
	MirrorCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	MirrorCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;
	MirrorCapture->FOVAngle = 68.0f;
	MirrorCapture->ShowFlags.SetMotionBlur(false);
	MirrorCapture->ShowFlags.SetBloom(false);
}

void ASLLyingMirror::BeginPlay()
{
	Super::BeginPlay();
	CaptureSize = FMath::Clamp(CaptureSize, 128, MaxCaptureResolution);
	EnsureRenderTargetAndMaterial();
	RefreshAutoHiddenActors();
	TimeSinceCaptureSec = CaptureIntervalSec;
}

void ASLLyingMirror::EnsureRenderTargetAndMaterial()
{
	UTextureRenderTarget2D* ActiveRT = RenderTargetAsset;
	if (!ActiveRT)
	{
		if (!RuntimeFallbackRT)
		{
			RuntimeFallbackRT = NewObject<UTextureRenderTarget2D>(this, TEXT("SL_MirrorRuntimeRT"));
			if (RuntimeFallbackRT)
			{
				RuntimeFallbackRT->bAutoGenerateMips = false;
				RuntimeFallbackRT->InitCustomFormat(CaptureSize, CaptureSize, PF_B8G8R8A8, false);
				RuntimeFallbackRT->UpdateResourceImmediate(true);
			}
		}
		ActiveRT = RuntimeFallbackRT;
	}

	if (MirrorCapture)
	{
		MirrorCapture->bCaptureEveryFrame = false;
		MirrorCapture->bCaptureOnMovement = false;
		MirrorCapture->TextureTarget = ActiveRT;
	}

	if (!MirrorBaseMaterial)
	{
		MirrorBaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SL_MirrorCapture.M_SL_MirrorCapture"));
	}

	if (MirrorSurfaceMesh && MirrorBaseMaterial && ActiveRT)
	{
		if (!MirrorMID)
		{
			MirrorMID = MirrorSurfaceMesh->CreateDynamicMaterialInstance(0, MirrorBaseMaterial);
		}
		if (MirrorMID)
		{
			MirrorMID->SetTextureParameterValue(TEXT("MirrorRT"), ActiveRT);
		}
	}
}

void ASLLyingMirror::AddHiddenCaptureActor(AActor* ActorToHide)
{
	if (MirrorCapture && ActorToHide)
	{
		MirrorCapture->HiddenActors.AddUnique(ActorToHide);
	}
}

void ASLLyingMirror::RefreshAutoHiddenActors()
{
	if (!MirrorCapture || !GetWorld())
	{
		return;
	}
	MirrorCapture->HiddenActors.AddUnique(this);

	const FVector MyLoc = GetActorLocation();
	const FName PlaybackTag(TEXT("SL_PlaybackOnly"));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Other = *It;
		if (!Other || Other == this) continue;
		if (Other->Tags.Contains(PlaybackTag))
		{
			MirrorCapture->HiddenActors.AddUnique(Other);
			continue;
		}
		bool bIsFrameActor = Other->Tags.Contains(FName(TEXT("SL_MirrorFrame"))) ||
			Other->GetName().Contains(TEXT("MirrorFrame")) || Other->GetName().Contains(TEXT("MirrorGlass"));
#if WITH_EDITOR
		const FString Label = Other->GetActorLabel();
		bIsFrameActor = bIsFrameActor || Label.Contains(TEXT("MirrorFrame")) || Label.Contains(TEXT("MirrorGlass"));
#endif
		if (bIsFrameActor && FVector::DistSquared(MyLoc, Other->GetActorLocation()) < (120.0f * 120.0f))
		{
			MirrorCapture->HiddenActors.AddUnique(Other);
		}
	}
}

bool ASLLyingMirror::EvaluateCaptureEligibility(const FVector& ViewerEyeLoc, const FVector& ViewerForward, FString& OutReason) const
{
	if (MirrorCapture && (MirrorCapture->bCaptureEveryFrame || MirrorCapture->bCaptureOnMovement))
	{
		OutReason = TEXT("InvalidUnboundedCaptureFlags");
		return false;
	}
	if (CaptureSize <= 0 || CaptureSize > MaxCaptureResolution)
	{
		OutReason = TEXT("ResolutionExceeds512Cap");
		return false;
	}

	const FVector MirrorLoc = MirrorRoot ? MirrorRoot->GetComponentLocation() : GetActorLocation();
	const FVector MirrorNormal = MirrorRoot ? MirrorRoot->GetForwardVector().GetSafeNormal() : GetActorForwardVector().GetSafeNormal();
	const FVector MirrorToViewer = ViewerEyeLoc - MirrorLoc;
	const float Dist = MirrorToViewer.Size();

	if (Dist > MaxActiveDistanceCm)
	{
		OutReason = TEXT("DistanceExceedsBudget");
		return false;
	}
	if (FVector::DotProduct(MirrorToViewer.GetSafeNormal(), MirrorNormal) <= 0.05f)
	{
		OutReason = TEXT("ViewerBehindMirror");
		return false;
	}

	const FVector DirTowardMirror = -MirrorToViewer.GetSafeNormal();
	const float LookDot = FVector::DotProduct(ViewerForward.GetSafeNormal(), DirTowardMirror);
	if (LookDot < MinFacingDot)
	{
		OutReason = TEXT("ViewerLookingAway");
		return false;
	}

	OutReason = TEXT("Eligible");
	return true;
}

bool ASLLyingMirror::CaptureMirrorFrameIfEligible(const FVector& ViewerEyeLoc, const FVector& ViewerForward, float DeltaTime)
{
	EnsureRenderTargetAndMaterial();

	FString Reason;
	if (!EvaluateCaptureEligibility(ViewerEyeLoc, ViewerForward, Reason))
	{
		return false;
	}

	TimeSinceCaptureSec += FMath::Max(0.0f, DeltaTime);
	if (TimeSinceCaptureSec < CaptureIntervalSec)
	{
		return false;
	}
	TimeSinceCaptureSec = 0.0f;

	if (!MirrorCapture || !MirrorCapture->TextureTarget)
	{
		return false;
	}

	const FVector MirrorLoc = MirrorRoot ? MirrorRoot->GetComponentLocation() : GetActorLocation();
	const FVector MirrorNormal = MirrorRoot ? MirrorRoot->GetForwardVector().GetSafeNormal() : GetActorForwardVector().GetSafeNormal();
	const FVector ReflectedDir = FMath::GetReflectionVector(ViewerForward.GetSafeNormal(), MirrorNormal).GetSafeNormal();

	FRotator RefRot = ReflectedDir.Rotation();
	RefRot.Pitch = FMath::ClampAngle(RefRot.Pitch, -28.0f, 28.0f);
	RefRot.Roll = 0.0f;

	FVector CamPos = MirrorLoc + MirrorNormal * 10.0f;
	CamPos.Z = FMath::Clamp(ViewerEyeLoc.Z, MirrorLoc.Z - 26.0f, MirrorLoc.Z + 26.0f);

	MirrorCapture->SetWorldLocationAndRotation(CamPos, RefRot);
	MirrorCapture->CaptureScene();
	++TotalCapturesExecuted;
	return true;
}

void ASLLyingMirror::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!GetWorld())
	{
		return;
	}

	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		FVector EyeLoc = FVector::ZeroVector;
		FRotator EyeRot = FRotator::ZeroRotator;
		PC->GetPlayerViewPoint(EyeLoc, EyeRot);
		CaptureMirrorFrameIfEligible(EyeLoc, EyeRot.Vector(), DeltaTime);
	}
}

bool ASLLyingMirror::ValidateBudgetCompliance(
	bool bCaptureEveryFrameEnabled,
	int32 ResX,
	int32 ResY,
	float TestDistanceCm,
	bool bDidCaptureAtDistance,
	FString& OutError)
{
	if (bCaptureEveryFrameEnabled)
	{
		OutError = TEXT("KNOWN-BAD-RED: bCaptureEveryFrame=true violates SceneCapture GPU budget!");
		return false;
	}
	if (ResX > MaxCaptureResolution || ResY > MaxCaptureResolution || ResX <= 0 || ResY <= 0)
	{
		OutError = FString::Printf(TEXT("KNOWN-BAD-RED: Resolution %dx%d exceeds 512x512 budget cap!"), ResX, ResY);
		return false;
	}
	if (TestDistanceCm > 800.0f && bDidCaptureAtDistance)
	{
		OutError = FString::Printf(TEXT("KNOWN-BAD-RED: Executed SceneCapture at %.1fcm (> 800cm guard)!"), TestDistanceCm);
		return false;
	}
	OutError.Reset();
	return true;
}
