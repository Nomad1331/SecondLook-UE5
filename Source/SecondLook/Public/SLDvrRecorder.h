#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SLDvrRecorder.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UCameraComponent;

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLDvrFrameMeta
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	float TimestampSec = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	FVector CameraLoc = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	FRotator CameraRot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	int32 RingSlotIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	int32 SequenceNumber = 0;
};

/**
 * Rolling 12-second (48 slots @ 4 Hz, 640x360) pre-allocated Bodycam DVR ring buffer.
 * Supports [R] hold + [A/D]/Wheel scrubbing and renders PlaybackOnly contradictions invisible to Eye-View.
 */
UCLASS(ClassGroup = (SecondLook), meta = (BlueprintSpawnableComponent))
class SECONDLOOK_API USLDvrRecorder : public UActorComponent
{
	GENERATED_BODY()

public:
	USLDvrRecorder();

	static constexpr int32 RingCapacity = 48;
	static constexpr int32 CaptureWidth = 640;
	static constexpr int32 CaptureHeight = 360;
	static constexpr float CaptureIntervalSec = 0.25f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|DVR")
	TObjectPtr<USceneCaptureComponent2D> DvrCapture = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "SecondLook|DVR")
	TArray<TObjectPtr<UTextureRenderTarget2D>> RingTargets;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	TArray<FSLDvrFrameMeta> RingMeta;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	bool bIsScrubbing = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	int32 WriteCursor = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	int32 ValidFrameCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	int32 TotalRecordedFrames = 0;

	/** Offset backwards in slots from the latest written frame (0 = newest, ValidFrameCount-1 = oldest). */
	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|DVR")
	int32 ScrubAgeSlots = 0;

	/** Binds owner camera & initializes the pre-allocated 48-slot ring buffer once. */
	void BindCaptureRig(UCameraComponent* InEyeCamera);

	/** Advances passive 4 Hz recording (or pauses cleanly while player holds [R] to scrub). */
	void TickRecorder(float DeltaTime, float WorldTimeSec);

	/** Records a metadata/capture frame directly (used by runtime capture and zero-allocation ring tests). */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|DVR")
	int32 CaptureNextSlot(float WorldTimeSec, const FVector& CamLoc, const FRotator& CamRot, bool bExecuteSceneCapture = true);

	/** Offsets DVR lens slightly away from nearby door jambs/walls so wide-angle playback never clips into trim. */
	static FVector ComputeSafeCaptureLocation(UWorld* World, const FVector& DesiredLoc, const FRotator& CamRot, const AActor* IgnoreActor);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|DVR")
	void SetScrubActive(bool bActive);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|DVR")
	int32 StepScrubOffset(int32 DeltaSlots);

	/** Purges recorded ring metadata & resets cursor cleanly (must run on Retry / Run Reset). */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|DVR")
	void ClearBuffer();

	UFUNCTION(BlueprintPure, Category = "SecondLook|DVR")
	static int32 ClampScrubAgeSlots(int32 RequestedAge, int32 AvailableCount, int32 MaxCapacity = 48);

	UFUNCTION(BlueprintPure, Category = "SecondLook|DVR")
	int32 GetScrubSlotIndex() const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|DVR")
	UTextureRenderTarget2D* GetScrubbedFrameTexture() const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|DVR")
	bool GetScrubbedFrameMeta(FSLDvrFrameMeta& OutMeta) const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|DVR")
	float GetScrubTimeOffsetSeconds() const;

	/** Configures hidden/show actors so SL_MirrorOnly is excluded and SL_PlaybackOnly is captured safely. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|DVR")
	void RefreshChannelIsolation(UWorld* World);

	/** Validates ring allocation count invariance (KNOWN-BAD-RED checks clamped OOB & wrap-around). */
	static bool ValidateRingIntegrity(int32 NumMetaSlots, int32 ExpectedCapacity, int32 RequestedOobIndex, int32 ClampedIndex, FString& OutError);

private:
	UPROPERTY(Transient)
	TWeakObjectPtr<UCameraComponent> CachedEyeCamera;

	float AccumulatorSec = 0.0f;
	bool bPoolInitialized = false;

	void EnsurePreallocatedRing(UWorld* World);
};
