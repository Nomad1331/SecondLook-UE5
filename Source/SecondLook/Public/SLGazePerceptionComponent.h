#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SLTypes.h"
#include "SLGazePerceptionComponent.generated.h"

/**
 * Evaluates whether a player camera is directly or peripherally observing a world target,
 * enforcing the core Second Look invariant that watched geometry never pops or shifts.
 */
UCLASS(ClassGroup = (SecondLook), meta = (BlueprintSpawnableComponent))
class SECONDLOOK_API USLGazePerceptionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USLGazePerceptionComponent();

	static constexpr float DirectConeDotThreshold = 0.616f;      // cos(52 deg)
	static constexpr float PeripheralConeDotThreshold = 0.250f;  // cos(~75.5 deg) hysteresis guard

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Perception")
	float DirectDotThreshold = DirectConeDotThreshold;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Perception")
	float PeripheralDotThreshold = PeripheralConeDotThreshold;

	/** Optional vertical offset applied to actor origin when tracing line of sight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Perception")
	FVector TargetTraceOffset = FVector(0.0f, 0.0f, 0.0f);

	/** Optional explicit primitive checked for render history & trace location (e.g. linked DoorLeafMesh). */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "SecondLook|Perception")
	TWeakObjectPtr<class UPrimitiveComponent> OverrideObservedPrimitive;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Perception")
	void SetObservedPrimitive(class UPrimitiveComponent* InPrimitive);

	/** Pure deterministic observer lock math shared by runtime and unit tests. */
	UFUNCTION(BlueprintPure, Category = "SecondLook|Perception")
	static ESLObserveState EvaluateObserverState(
		const FVector& ViewerEyeLoc,
		const FVector& ViewerForward,
		const FVector& TargetLoc,
		bool bHasLineOfSight,
		bool bRecentlyRendered,
		float InDirectDotThreshold = 0.616f,
		float InPeripheralDotThreshold = 0.250f);

	/** Returns true only when state is UnobservedShift (never mutate while watched/guarded). */
	UFUNCTION(BlueprintPure, Category = "SecondLook|Perception")
	static bool CanSafelyMutate(ESLObserveState ObserveState);

	/** Checks ECC_Visibility line of sight from viewer eye to target point, ignoring ViewerActor and TargetActor. */
	static bool HasClearLineOfSight(
		UWorld* World,
		const FVector& ViewerEyeLoc,
		const FVector& TargetLoc,
		const AActor* ViewerActor = nullptr,
		const AActor* TargetActor = nullptr);

	/** Evaluates live actor visibility combining cone dot product, ECC_Visibility LOS, and optional WasRecentlyRendered. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|Perception")
	ESLObserveState ComputeTargetObserveState(
		UWorld* World,
		const FVector& ViewerEyeLoc,
		const FVector& ViewerForward,
		const AActor* ViewerActor = nullptr,
		bool bEnforceRenderHistory = true) const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|Perception")
	static bool IsPlayerObservingState(ESLObserveState State);
};
