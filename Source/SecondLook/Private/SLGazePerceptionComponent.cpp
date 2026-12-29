#include "SLGazePerceptionComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

USLGazePerceptionComponent::USLGazePerceptionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ESLObserveState USLGazePerceptionComponent::EvaluateObserverState(
	const FVector& ViewerEyeLoc,
	const FVector& ViewerForward,
	const FVector& TargetLoc,
	bool bHasLineOfSight,
	bool bRecentlyRendered,
	float InDirectDotThreshold,
	float InPeripheralDotThreshold)
{
	if (!bHasLineOfSight || !bRecentlyRendered)
	{
		return ESLObserveState::UnobservedShift;
	}

	const FVector ToTarget = (TargetLoc - ViewerEyeLoc).GetSafeNormal();
	const FVector ForwardNorm = ViewerForward.GetSafeNormal();
	if (ToTarget.IsNearlyZero() || ForwardNorm.IsNearlyZero())
	{
		return ESLObserveState::DirectObserve;
	}

	const float Dot = FVector::DotProduct(ForwardNorm, ToTarget);
	if (Dot >= InDirectDotThreshold)
	{
		return ESLObserveState::DirectObserve;
	}
	if (Dot >= InPeripheralDotThreshold)
	{
		return ESLObserveState::PeripheralGuard;
	}
	return ESLObserveState::UnobservedShift;
}

bool USLGazePerceptionComponent::CanSafelyMutate(ESLObserveState ObserveState)
{
	return ObserveState == ESLObserveState::UnobservedShift;
}

bool USLGazePerceptionComponent::IsPlayerObservingState(ESLObserveState State)
{
	return State != ESLObserveState::UnobservedShift;
}

bool USLGazePerceptionComponent::HasClearLineOfSight(
	UWorld* World,
	const FVector& ViewerEyeLoc,
	const FVector& TargetLoc,
	const AActor* ViewerActor,
	const AActor* TargetActor)
{
	if (!World)
	{
		return true;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SLGazeLOS), true);
	if (ViewerActor)
	{
		Params.AddIgnoredActor(ViewerActor);
	}
	if (TargetActor)
	{
		Params.AddIgnoredActor(TargetActor);
	}

	FHitResult Hit;
	const bool bBlocked = World->LineTraceSingleByChannel(Hit, ViewerEyeLoc, TargetLoc, ECC_Visibility, Params);
	if (!bBlocked)
	{
		return true;
	}

	// Grazing hit within 15cm of target center counts as visible to the player.
	return FVector::DistSquared(Hit.ImpactPoint, TargetLoc) <= (15.0f * 15.0f);
}

void USLGazePerceptionComponent::SetObservedPrimitive(UPrimitiveComponent* InPrimitive)
{
	OverrideObservedPrimitive = InPrimitive;
}

ESLObserveState USLGazePerceptionComponent::ComputeTargetObserveState(
	UWorld* World,
	const FVector& ViewerEyeLoc,
	const FVector& ViewerForward,
	const AActor* ViewerActor,
	bool bEnforceRenderHistory) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return ESLObserveState::DirectObserve;
	}

	UPrimitiveComponent* ObservedPrim = OverrideObservedPrimitive.Get();
	if (!ObservedPrim)
	{
		TArray<UStaticMeshComponent*> Meshes;
		Owner->GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* SMC : Meshes)
		{
			if (SMC && SMC->GetStaticMesh() != nullptr && SMC->IsVisible())
			{
				ObservedPrim = SMC;
				break;
			}
		}
	}

	const FVector TargetLoc = (ObservedPrim ? ObservedPrim->GetComponentLocation() : Owner->GetActorLocation()) + TargetTraceOffset;
	const AActor* TargetActor = (ObservedPrim && ObservedPrim->GetOwner()) ? ObservedPrim->GetOwner() : Owner;
	const bool bHasLOS = HasClearLineOfSight(World, ViewerEyeLoc, TargetLoc, ViewerActor, TargetActor);

	bool bRecentlyRendered = true;
	if (bEnforceRenderHistory && ObservedPrim && World && World->IsGameWorld() && World->GetGameViewport() != nullptr && World->GetTimeSeconds() > 0.35f)
	{
		bRecentlyRendered = ObservedPrim->WasRecentlyRendered(0.25f);
	}

	return EvaluateObserverState(
		ViewerEyeLoc,
		ViewerForward,
		TargetLoc,
		bHasLOS,
		bRecentlyRendered,
		DirectDotThreshold,
		PeripheralDotThreshold);
}
