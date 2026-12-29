#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SLTypes.h"
#include "SLPerceptionDirector.generated.h"

class ASLAnomalyProp;
class ASLLyingMirror;

/**
 * Escalates psychological anomaly density cleanly across Acts 1-4 while enforcing strict cooldown pacing.
 */
UCLASS()
class SECONDLOOK_API USLPerceptionDirector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr float HardMinCooldownFloorSec = 2.0f;

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Director")
	int32 CurrentAct = 1;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Director")
	float TensionLevel = 0.20f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Director")
	float TimeSinceLastMajorShiftSec = 10.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Director")
	int32 MajorShiftsTriggered = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Director")
	TArray<FString> TelemetryLog;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Director")
	void SetActLevel(int32 NewAct);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Director")
	void AddTension(float Delta);

	UFUNCTION(BlueprintPure, Category = "SecondLook|Director")
	float GetEffectiveCooldownSeconds() const;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Director")
	void ResetDirectorState();

	/** Advances cooldown timer and triggers at most one unobserved shift if cooldown permits. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|Director")
	bool TickDirector(float DeltaTime, const FVector& ViewerEyeLoc, const FVector& ViewerForward, const AActor* ViewerActor = nullptr, bool bEnforceRenderHistory = true);

	/** Evaluates whether triggering a shift under RequestedCooldownSec respects pacing floor (KNOWN-BAD-RED < 2.0s). */
	UFUNCTION(BlueprintPure, Category = "SecondLook|Director")
	static bool ValidateCooldownFloor(float RequestedCooldownSec, FString& OutError);

	/** Finds all MirrorOnly tagged actors/primitives and marks them bVisibleInSceneCaptureOnly = true. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|Director")
	static int32 EnforceMirrorOnlyIsolation(UWorld* World);
};
