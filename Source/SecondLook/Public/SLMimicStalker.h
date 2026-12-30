#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLHouseLayout.h"
#include "SLTypes.h"
#include "SLMimicStalker.generated.h"

class USceneComponent;
class USkeletalMeshComponent;
class USLGazePerceptionComponent;

UENUM(BlueprintType)
enum class ESLMimicState : uint8
{
	DormantObserve UMETA(DisplayName = "Dormant Distant Observe"),
	UncannyLurk    UMETA(DisplayName = "Uncanny Lurk (Unseen Advance)"),
	ObserveFreeze  UMETA(DisplayName = "Observe Freeze (Stare-Locked)"),
	BreathMimic    UMETA(DisplayName = "Doorstep Footstep/Breath Mimic"),
	CornerAmbush   UMETA(DisplayName = "Adaptive Closet/Route Ambush"),
	Retreat        UMETA(DisplayName = "Silent Retreat")
};

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLMimicBlackboard
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	ESLObserveState ObserveState = ESLObserveState::UnobservedShift;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	bool bLitByPlayerFlashlight = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	float DistanceToPlayerCm = 9999.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	float DirectObserveDot = -1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	FString PlayerRoomId = TEXT("Foyer");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	FString StalkerRoomId = TEXT("HallwayB");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	FVector LastKnownPlayerLoc = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLMimicHabitWeights
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	float ClosetBiasWeight = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	float DarkStalkAggression = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	float PlaybackDistractWeight = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	FString PreferredAmbushRoom = TEXT("HallwayA");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	bool bShouldCheckClosetFirst = false;
};

/**
 * "The Thing That Looks Human" — Gaze-reactive humanoid stalker using doorway room-graph BFS
 * and FSLHabitProfile adaptation. Freezes dead still when directly stared at or flashed.
 */
UCLASS()
class SECONDLOOK_API ASLMimicStalker : public AActor
{
	GENERATED_BODY()

public:
	ASLMimicStalker();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|AI")
	TObjectPtr<USceneComponent> StalkerRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|AI")
	TObjectPtr<USkeletalMeshComponent> StalkerMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|AI")
	TObjectPtr<USLGazePerceptionComponent> Perception;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|AI")
	float UnseenAdvanceSpeedCmPerSec = 145.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|AI")
	float RetreatSpeedCmPerSec = 235.0f;

	/** Minimum time spent before switching non-freeze states to prevent boundary flicker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|AI")
	float StateHysteresisSec = 0.42f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	ESLMimicState CurrentState = ESLMimicState::DormantObserve;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	FSLMimicBlackboard Blackboard;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	FSLMimicHabitWeights AdaptationWeights;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	FVector LastTickMoveDelta = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|AI")
	int32 MimicAudioCuesEmitted = 0;

	/** Computes adaptive stalking weights & ambush priority directly from player habit telemetry. */
	UFUNCTION(BlueprintPure, Category = "SecondLook|AI")
	static FSLMimicHabitWeights ComputeAdaptationWeights(const FSLHabitProfile& Profile);

	/** Evaluates perception + FSM + movement step (shared by live Tick and deterministic tests). */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|AI")
	void StepStalkerAI(
		float DeltaTime,
		const FVector& ViewerEyeLoc,
		const FVector& ViewerForward,
		bool bPlayerFlashlightOn,
		bool bPlayerScrubbingDvr,
		const FSLHabitProfile& HabitProfile,
		const AActor* ViewerActor = nullptr,
		bool bEnforceRenderHistory = true);

	/** Resets stalker position, path queue, and state cleanly between runs. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|AI")
	void ResetStalker(const FVector& SpawnLoc, const FRotator& SpawnRot);

	/** Validates stare-freeze invariant: moving while ObservedDirect + Flashlit fails (KNOWN-BAD-RED). */
	UFUNCTION(BlueprintPure, Category = "SecondLook|Safety")
	static bool ValidateFreezeInvariant(float ObserveDot, bool bLitByFlashlight, float ActualMovedDistanceCm, FString& OutError);

private:
	FSLHouseLayoutSpec CachedHouseSpec;
	TArray<FVector> WaypointQueue;
	float PerceptionTimerSec = 0.0f;
	float TimeInStateSec = 1.0f;
	float AudioMimicCooldownSec = 2.0f;
	float UncannyTiltDeg = 0.0f;
	bool bPlayingStalkAnim = false;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> CachedIdleAnim = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> CachedStalkAnim = nullptr;

	void RefreshHouseSpec();
	void UpdatePerceptionFacts(
		const FVector& ViewerEyeLoc,
		const FVector& ViewerForward,
		bool bPlayerFlashlightOn,
		const AActor* ViewerActor,
		bool bEnforceRenderHistory);
	ESLMimicState DecideNextState(bool bPlayerScrubbingDvr) const;
	void TransitionToState(ESLMimicState NextState);
	void BuildWaypointsToRoom(const FString& TargetRoomId);
	void SteerAlongWaypoints(float DeltaTime, float SpeedCmPerSec);
};
