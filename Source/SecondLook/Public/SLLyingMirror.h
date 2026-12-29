#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLLyingMirror.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Budget-capped (<=512x512, distance & facing gated) SceneCapture2D mirror revealing MirrorOnly contradictions.
 */
UCLASS()
class SECONDLOOK_API ASLLyingMirror : public AActor
{
	GENERATED_BODY()

public:
	ASLLyingMirror();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	static constexpr int32 MaxCaptureResolution = 512;
	static constexpr float DefaultMaxActiveDistanceCm = 700.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Mirror")
	TObjectPtr<USceneComponent> MirrorRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Mirror")
	TObjectPtr<UStaticMeshComponent> MirrorSurfaceMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Mirror")
	TObjectPtr<USceneCaptureComponent2D> MirrorCapture;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Mirror")
	FString MirrorId = TEXT("Mirror");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Mirror")
	TObjectPtr<UTextureRenderTarget2D> RenderTargetAsset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Mirror")
	TObjectPtr<UMaterialInterface> MirrorBaseMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Mirror")
	float MaxActiveDistanceCm = DefaultMaxActiveDistanceCm;

	/** Minimum dot between viewer forward and direction-into-mirror before capture pauses. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Mirror")
	float MinFacingDot = 0.15f;

	/** Capture interval throttle (0.033s = max 30 Hz when active to guarantee <=1.8ms GPU avg). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Mirror")
	float CaptureIntervalSec = 0.033f;

	/** Target width/height (must never exceed MaxCaptureResolution = 512). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Mirror")
	int32 CaptureSize = 512;

	/** Outward mirror facing direction in actor local space (+X by default). */
	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Mirror")
	int32 TotalCapturesExecuted = 0;

	UFUNCTION(BlueprintPure, Category = "SecondLook|Mirror")
	bool EvaluateCaptureEligibility(const FVector& ViewerEyeLoc, const FVector& ViewerForward, FString& OutReason) const;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Mirror")
	bool CaptureMirrorFrameIfEligible(const FVector& ViewerEyeLoc, const FVector& ViewerForward, float DeltaTime);

	/** Registers actor to be hidden from this mirror's capture (e.g., backing wall or frame). */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|Mirror")
	void AddHiddenCaptureActor(AActor* ActorToHide);

	/** Discovers nearby MirrorFrame & actor itself so reflection is never occluded by its own frame. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|Mirror")
	void RefreshAutoHiddenActors();

	/** Validates frame-budget constraints (KNOWN-BAD-RED rejects bCaptureEveryFrame, >512px, or capture >800cm). */
	static bool ValidateBudgetCompliance(
		bool bCaptureEveryFrameEnabled,
		int32 ResX,
		int32 ResY,
		float TestDistanceCm,
		bool bDidCaptureAtDistance,
		FString& OutError);

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MirrorMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RuntimeFallbackRT = nullptr;

	float TimeSinceCaptureSec = 1.0f;

	void EnsureRenderTargetAndMaterial();
};
