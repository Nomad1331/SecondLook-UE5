#include "SLPerceptionDirector.h"
#include "SLAnomalyProp.h"
#include "SLGazePerceptionComponent.h"
#include "SecondLook.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void USLPerceptionDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	ResetDirectorState();
	const int32 IsolatedCount = EnforceMirrorOnlyIsolation(&InWorld);
	if (IsolatedCount > 0)
	{
		UE_LOG(LogSecondLook, Log, TEXT("SL_DIRECTOR: Isolated %d MirrorOnly primitives cleanly."), IsolatedCount);
	}
}

void USLPerceptionDirector::ResetDirectorState()
{
	CurrentAct = 1;
	TensionLevel = 0.20f;
	TimeSinceLastMajorShiftSec = 10.0f;
	MajorShiftsTriggered = 0;
	TelemetryLog.Reset();
}

void USLPerceptionDirector::SetActLevel(int32 NewAct)
{
	CurrentAct = FMath::Clamp(NewAct, 1, 4);
	switch (CurrentAct)
	{
	case 1: TensionLevel = FMath::Max(TensionLevel, 0.20f); break;
	case 2: TensionLevel = FMath::Max(TensionLevel, 0.48f); break;
	case 3: TensionLevel = FMath::Max(TensionLevel, 0.74f); break;
	case 4: TensionLevel = FMath::Max(TensionLevel, 0.96f); break;
	default: break;
	}
}

void USLPerceptionDirector::AddTension(float Delta)
{
	TensionLevel = FMath::Clamp(TensionLevel + Delta, 0.0f, 1.0f);
}

float USLPerceptionDirector::GetEffectiveCooldownSeconds() const
{
	// Smooth escalation across Tension 0 -> 1 from 5.0s down to 2.6s (strictly above 2.0s floor)
	const float Cooldown = FMath::Lerp(5.0f, 2.6f, FMath::Clamp(TensionLevel, 0.0f, 1.0f));
	return FMath::Max(HardMinCooldownFloorSec, Cooldown);
}

bool USLPerceptionDirector::ValidateCooldownFloor(float RequestedCooldownSec, FString& OutError)
{
	if (RequestedCooldownSec < HardMinCooldownFloorSec)
	{
		OutError = FString::Printf(
			TEXT("KNOWN-BAD-RED: Director cooldown %.2fs violates minimum %.2fs anti-spam floor!"),
			RequestedCooldownSec, HardMinCooldownFloorSec);
		return false;
	}
	OutError.Reset();
	return true;
}

bool USLPerceptionDirector::TickDirector(
	float DeltaTime,
	const FVector& ViewerEyeLoc,
	const FVector& ViewerForward,
	const AActor* ViewerActor,
	bool bEnforceRenderHistory)
{
	TimeSinceLastMajorShiftSec += FMath::Max(0.0f, DeltaTime);

	const float RequiredCooldown = GetEffectiveCooldownSeconds();
	if (TimeSinceLastMajorShiftSec < RequiredCooldown)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	TArray<ASLAnomalyProp*> Candidates;
	for (TActorIterator<ASLAnomalyProp> It(World); It; ++It)
	{
		ASLAnomalyProp* Prop = *It;
		if (!Prop || (Prop->bShiftOnce && Prop->bIsShifted))
		{
			continue;
		}
		if (Prop->bRequireSeenOnceBeforeShift && !Prop->bHasBeenSeenOnce && Prop->Perception)
		{
			const ESLObserveState Obs = Prop->Perception->ComputeTargetObserveState(World, ViewerEyeLoc, ViewerForward, ViewerActor, bEnforceRenderHistory);
			if (!USLGazePerceptionComponent::CanSafelyMutate(Obs))
			{
				Prop->bHasBeenSeenOnce = true;
			}
		}
		Candidates.Add(Prop);
	}
	Candidates.Sort([](const ASLAnomalyProp& A, const ASLAnomalyProp& B)
	{
		return A.DirectorPriority > B.DirectorPriority;
	});

	for (ASLAnomalyProp* Prop : Candidates)
	{
		if (Prop->TryShiftWhileUnobserved(ViewerEyeLoc, ViewerForward, ViewerActor, bEnforceRenderHistory))
		{
			TimeSinceLastMajorShiftSec = 0.0f;
			++MajorShiftsTriggered;
			AddTension(0.08f);
			if (TelemetryLog.Num() >= 64)
			{
				TelemetryLog.RemoveAt(0);
			}
			TelemetryLog.Add(FString::Printf(TEXT("Act=%d Tension=%.2f Shifted=%s"),
				CurrentAct, TensionLevel, *Prop->AnomalyId));
			return true;
		}
	}

	return false;
}

int32 USLPerceptionDirector::EnforceMirrorOnlyIsolation(UWorld* World)
{
	if (!World)
	{
		return 0;
	}
	int32 Count = 0;
	const FName MirrorTag(TEXT("SL_MirrorOnly"));
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !Actor->Tags.Contains(MirrorTag))
		{
			continue;
		}
		Actor->SetActorHiddenInGame(false);
		TArray<UPrimitiveComponent*> Prims;
		Actor->GetComponents<UPrimitiveComponent>(Prims);
		for (UPrimitiveComponent* P : Prims)
		{
			if (P)
			{
				P->SetHiddenInGame(false);
				P->SetVisibleInSceneCaptureOnly(true);
				++Count;
			}
		}
	}
	return Count;
}
