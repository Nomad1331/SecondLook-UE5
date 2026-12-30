#include "SLDvrRecorder.h"
#include "SecondLook.h"

#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/HitResult.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"

USLDvrRecorder::USLDvrRecorder()
{
	PrimaryComponentTick.bCanEverTick = false;

	RingMeta.SetNum(RingCapacity);
	DvrCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("DvrCapture"));
	DvrCapture->bCaptureEveryFrame = false;
	DvrCapture->bCaptureOnMovement = false;
	DvrCapture->bAlwaysPersistRenderingState = true;
	DvrCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	DvrCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;
	DvrCapture->FOVAngle = 86.0f;
	DvrCapture->ShowFlags.SetMotionBlur(false);
	DvrCapture->ShowFlags.SetBloom(false);
}

void USLDvrRecorder::BindCaptureRig(UCameraComponent* InEyeCamera)
{
	CachedEyeCamera = InEyeCamera;
	if (DvrCapture && InEyeCamera)
	{
		DvrCapture->AttachToComponent(InEyeCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}
	if (RingMeta.Num() != RingCapacity)
	{
		RingMeta.SetNum(RingCapacity);
	}
	if (UWorld* W = GetWorld())
	{
		EnsurePreallocatedRing(W);
		RefreshChannelIsolation(W);
	}
}

void USLDvrRecorder::EnsurePreallocatedRing(UWorld* World)
{
	if (bPoolInitialized)
	{
		return;
	}
	// Allocate GPU RenderTargets once only when a real rendering viewport exists (skip NullRHI headless tests)
	if (!FApp::CanEverRender() || !World || !World->IsGameWorld() || World->GetGameViewport() == nullptr)
	{
		return;
	}

	bPoolInitialized = true;
	RingTargets.Reserve(RingCapacity);
	for (int32 i = 0; i < RingCapacity; ++i)
	{
		UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this, *FString::Printf(TEXT("SL_DvrSlotRT_%02d"), i));
		if (RT)
		{
			RT->bAutoGenerateMips = false;
			RT->RenderTargetFormat = RTF_RGBA8_SRGB;
			RT->InitCustomFormat(CaptureWidth, CaptureHeight, PF_B8G8R8A8, false);
			RT->UpdateResourceImmediate(true);
		}
		RingTargets.Add(RT);
	}
}

void USLDvrRecorder::RefreshChannelIsolation(UWorld* World)
{
	if (!DvrCapture || !World)
	{
		return;
	}
	if (AActor* Owner = GetOwner())
	{
		DvrCapture->HiddenActors.AddUnique(Owner);
	}

	const FName MirrorTag(TEXT("SL_MirrorOnly"));
	const FName PlaybackTag(TEXT("SL_PlaybackOnly"));
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor) continue;
		if (Actor->Tags.Contains(MirrorTag))
		{
			DvrCapture->HiddenActors.AddUnique(Actor);
		}
		else if (Actor->Tags.Contains(PlaybackTag))
		{
			Actor->SetActorHiddenInGame(false);
			TArray<UPrimitiveComponent*> Prims;
			Actor->GetComponents<UPrimitiveComponent>(Prims);
			for (UPrimitiveComponent* P : Prims)
			{
				if (P)
				{
					P->SetHiddenInGame(false);
					P->SetVisibleInSceneCaptureOnly(true);
				}
			}
		}
	}
}

void USLDvrRecorder::TickRecorder(float DeltaTime, float WorldTimeSec)
{
	if (bIsScrubbing)
	{
		return;
	}
	if (UWorld* W = GetWorld())
	{
		EnsurePreallocatedRing(W);
	}

	AccumulatorSec += FMath::Max(0.0f, DeltaTime);
	if (AccumulatorSec < CaptureIntervalSec)
	{
		return;
	}
	AccumulatorSec = 0.0f;

	FVector Loc = FVector::ZeroVector;
	FRotator Rot = FRotator::ZeroRotator;
	if (CachedEyeCamera.IsValid())
	{
		Loc = CachedEyeCamera->GetComponentLocation();
		Rot = CachedEyeCamera->GetComponentRotation();
	}
	else if (const AActor* Owner = GetOwner())
	{
		Loc = Owner->GetActorLocation();
		Rot = Owner->GetActorRotation();
	}

	CaptureNextSlot(WorldTimeSec, Loc, Rot, true);
}

FVector USLDvrRecorder::ComputeSafeCaptureLocation(UWorld* World, const FVector& DesiredLoc, const FRotator& CamRot, const AActor* IgnoreActor)
{
	if (!World) return DesiredLoc;
	const FVector Fwd = CamRot.Vector().GetSafeNormal();
	const FVector Right = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Y).GetSafeNormal();
	FCollisionQueryParams Params;
	if (IgnoreActor) Params.AddIgnoredActor(IgnoreActor);

	// Push away slightly from immediate lateral door jambs so edge trim cannot occupy 30% of DVR frame
	FVector Adjusted = DesiredLoc;
	FHitResult HitR, HitL;
	const bool bBlockedR = World->SweepSingleByChannel(HitR, DesiredLoc, DesiredLoc + Right * 22.0f, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(8.0f), Params);
	const bool bBlockedL = World->SweepSingleByChannel(HitL, DesiredLoc, DesiredLoc - Right * 22.0f, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(8.0f), Params);
	if (bBlockedR && !bBlockedL)
	{
		Adjusted -= Right * 10.0f;
	}
	else if (bBlockedL && !bBlockedR)
	{
		Adjusted += Right * 10.0f;
	}

	FHitResult HitFwd;
	if (!World->SweepSingleByChannel(HitFwd, Adjusted, Adjusted + Fwd * 12.0f, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(10.0f), Params))
	{
		Adjusted += Fwd * 8.0f;
	}
	return Adjusted;
}

int32 USLDvrRecorder::CaptureNextSlot(float WorldTimeSec, const FVector& CamLoc, const FRotator& CamRot, bool bExecuteSceneCapture)
{
	if (RingMeta.Num() != RingCapacity)
	{
		RingMeta.SetNum(RingCapacity);
	}

	const FVector SafeLoc = (bExecuteSceneCapture && GetWorld()) ? ComputeSafeCaptureLocation(GetWorld(), CamLoc, CamRot, GetOwner()) : CamLoc;
	const int32 WrittenIdx = WriteCursor;
	FSLDvrFrameMeta& Meta = RingMeta[WrittenIdx];
	Meta.bValid = true;
	Meta.TimestampSec = WorldTimeSec;
	Meta.CameraLoc = SafeLoc;
	Meta.CameraRot = CamRot;
	Meta.RingSlotIndex = WrittenIdx;
	Meta.SequenceNumber = TotalRecordedFrames + 1;

	if (bExecuteSceneCapture && DvrCapture && RingTargets.IsValidIndex(WrittenIdx) && RingTargets[WrittenIdx])
	{
		RefreshChannelIsolation(GetWorld());
		DvrCapture->SetWorldLocationAndRotation(SafeLoc, CamRot);
		DvrCapture->TextureTarget = RingTargets[WrittenIdx];
		DvrCapture->CaptureScene();
	}

	WriteCursor = (WriteCursor + 1) % RingCapacity;
	ValidFrameCount = FMath::Min(ValidFrameCount + 1, RingCapacity);
	++TotalRecordedFrames;
	return WrittenIdx;
}

void USLDvrRecorder::SetScrubActive(bool bActive)
{
	bIsScrubbing = bActive;
	if (bActive)
	{
		// Start just slightly behind live frame when entering scrub if history exists
		const int32 InitialAge = (ValidFrameCount > 1) ? 1 : 0;
		ScrubAgeSlots = ClampScrubAgeSlots(InitialAge, ValidFrameCount, RingCapacity);
	}
	else
	{
		ScrubAgeSlots = 0;
	}
}

int32 USLDvrRecorder::ClampScrubAgeSlots(int32 RequestedAge, int32 AvailableCount, int32 MaxCapacity)
{
	const int32 MaxValidAge = FMath::Max(0, FMath::Min(AvailableCount, MaxCapacity) - 1);
	return FMath::Clamp(RequestedAge, 0, MaxValidAge);
}

int32 USLDvrRecorder::StepScrubOffset(int32 DeltaSlots)
{
	// Negative DeltaSlots ([A] / wheel down) increases ScrubAgeSlots further back in time
	const int32 Requested = ScrubAgeSlots - DeltaSlots;
	ScrubAgeSlots = ClampScrubAgeSlots(Requested, ValidFrameCount, RingCapacity);
	return ScrubAgeSlots;
}

int32 USLDvrRecorder::GetScrubSlotIndex() const
{
	if (ValidFrameCount <= 0)
	{
		return 0;
	}
	const int32 NewestIdx = (WriteCursor - 1 + RingCapacity) % RingCapacity;
	const int32 ClampedAge = ClampScrubAgeSlots(ScrubAgeSlots, ValidFrameCount, RingCapacity);
	return (NewestIdx - ClampedAge + RingCapacity) % RingCapacity;
}

UTextureRenderTarget2D* USLDvrRecorder::GetScrubbedFrameTexture() const
{
	if (ValidFrameCount <= 0)
	{
		return nullptr;
	}
	const int32 Idx = GetScrubSlotIndex();
	return RingTargets.IsValidIndex(Idx) ? RingTargets[Idx].Get() : nullptr;
}

bool USLDvrRecorder::GetScrubbedFrameMeta(FSLDvrFrameMeta& OutMeta) const
{
	if (ValidFrameCount <= 0)
	{
		OutMeta = FSLDvrFrameMeta();
		return false;
	}
	const int32 Idx = GetScrubSlotIndex();
	if (RingMeta.IsValidIndex(Idx) && RingMeta[Idx].bValid)
	{
		OutMeta = RingMeta[Idx];
		return true;
	}
	OutMeta = FSLDvrFrameMeta();
	return false;
}

float USLDvrRecorder::GetScrubTimeOffsetSeconds() const
{
	return -static_cast<float>(ClampScrubAgeSlots(ScrubAgeSlots, ValidFrameCount, RingCapacity)) * CaptureIntervalSec;
}

void USLDvrRecorder::ClearBuffer()
{
	bIsScrubbing = false;
	WriteCursor = 0;
	ValidFrameCount = 0;
	TotalRecordedFrames = 0;
	ScrubAgeSlots = 0;
	AccumulatorSec = 0.0f;
	for (FSLDvrFrameMeta& M : RingMeta)
	{
		M = FSLDvrFrameMeta();
	}
}

bool USLDvrRecorder::ValidateRingIntegrity(int32 NumMetaSlots, int32 ExpectedCapacity, int32 RequestedOobIndex, int32 ClampedIndex, FString& OutError)
{
	if (NumMetaSlots != ExpectedCapacity)
	{
		OutError = FString::Printf(TEXT("KNOWN-BAD-RED: Ring buffer reallocated (%d != %d)!"), NumMetaSlots, ExpectedCapacity);
		return false;
	}
	if (ClampedIndex < 0 || ClampedIndex >= ExpectedCapacity)
	{
		OutError = FString::Printf(TEXT("KNOWN-BAD-RED: Unclamped OOB scrub index %d escaped bounds [0..%d)!"), ClampedIndex, ExpectedCapacity);
		return false;
	}
	if (RequestedOobIndex >= ExpectedCapacity && ClampedIndex >= ExpectedCapacity)
	{
		OutError = TEXT("KNOWN-BAD-RED: OOB high index was not clamped!");
		return false;
	}
	OutError.Reset();
	return true;
}
