#include "SLAnomalyProp.h"
#include "SLAudioEngine.h"
#include "SLDoorActor.h"
#include "SLGazePerceptionComponent.h"
#include "SecondLook.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

ASLAnomalyProp::ASLAnomalyProp()
{
	PrimaryActorTick.bCanEverTick = false;

	PropRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PropRoot"));
	SetRootComponent(PropRoot);

	PropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PropMesh"));
	PropMesh->SetupAttachment(PropRoot);

	Perception = CreateDefaultSubobject<USLGazePerceptionComponent>(TEXT("Perception"));
}

void ASLAnomalyProp::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisualState(bIsShifted);
	BindObservedTarget();
}

void ASLAnomalyProp::BindObservedTarget()
{
	if (AnomalyKind == ESLAnomalyKind::DoorBehindShift && Perception && !Perception->OverrideObservedPrimitive.IsValid())
	{
		if (ASLDoorActor* Door = ResolveTargetDoor())
		{
			Perception->SetObservedPrimitive(Door->DoorLeafMesh);
		}
	}
}

bool ASLAnomalyProp::ValidateSafetyInvariant(FString& OutError) const
{
	if (bAllowSwapWhileWatched)
	{
		OutError = FString::Printf(TEXT("Anomaly '%s' has bAllowSwapWhileWatched=true (violates ObserverLock invariant)"), *AnomalyId);
		return false;
	}
	OutError.Reset();
	return true;
}

bool ASLAnomalyProp::ValidateNavClearance(UWorld* World, FString& OutError) const
{
	const float ShiftDistSq = ShiftedRelativeOffset.SizeSquared2D();
	const float MaxDistSq = FMath::Max(1.0f, MaxAllowedShiftCm) * FMath::Max(1.0f, MaxAllowedShiftCm);
	if (ShiftDistSq > MaxDistSq)
	{
		OutError = FString::Printf(TEXT("Anomaly '%s' shift %.1fcm exceeds MaxAllowedShiftCm %.1fcm"),
			*AnomalyId, FMath::Sqrt(ShiftDistSq), MaxAllowedShiftCm);
		return false;
	}
	if (FMath::Abs(ShiftedRelativeOffset.Z - NormalRelativeOffset.Z) > 25.0f)
	{
		OutError = FString::Printf(TEXT("Anomaly '%s' vertical shift exceeds floor grounding tolerance"), *AnomalyId);
		return false;
	}
	OutError.Reset();
	return true;
}

ASLDoorActor* ASLAnomalyProp::ResolveTargetDoor() const
{
	if (TargetDoorId.IsEmpty() || !GetWorld())
	{
		return nullptr;
	}
	for (TActorIterator<ASLDoorActor> It(GetWorld()); It; ++It)
	{
		ASLDoorActor* Door = *It;
		if (Door && Door->DoorId == TargetDoorId)
		{
			return Door;
		}
	}
	return nullptr;
}

void ASLAnomalyProp::ApplyVisualState(bool bNextShifted)
{
	bIsShifted = bNextShifted;
	if (PropMesh)
	{
		PropMesh->SetRelativeLocation(bIsShifted ? ShiftedRelativeOffset : NormalRelativeOffset);
		PropMesh->SetRelativeRotation(bIsShifted ? ShiftedRelativeRot : NormalRelativeRot);
		UMaterialInterface* TargetMat = bIsShifted ? ShiftedMaterial.Get() : NormalMaterial.Get();
		if (TargetMat)
		{
			PropMesh->SetMaterial(0, TargetMat);
		}
	}
}

bool ASLAnomalyProp::TryShiftWhileUnobserved(
	const FVector& ViewerEyeLoc,
	const FVector& ViewerForward,
	const AActor* ViewerActor,
	bool bEnforceRenderHistory)
{
	FString ErrorMsg;
	if (!ValidateSafetyInvariant(ErrorMsg))
	{
		UE_LOG(LogSecondLook, Error, TEXT("%s"), *ErrorMsg);
		return false;
	}
	if (!ValidateNavClearance(GetWorld(), ErrorMsg))
	{
		UE_LOG(LogSecondLook, Warning, TEXT("%s"), *ErrorMsg);
		return false;
	}
	if (bShiftOnce && bIsShifted)
	{
		return false;
	}

	BindObservedTarget();
	const ESLObserveState State = Perception
		? Perception->ComputeTargetObserveState(GetWorld(), ViewerEyeLoc, ViewerForward, ViewerActor, bEnforceRenderHistory)
		: ESLObserveState::DirectObserve;

	if (!USLGazePerceptionComponent::CanSafelyMutate(State))
	{
		bHasBeenSeenOnce = true;
		++BlockedWhileWatchedCount;
		return false;
	}
	if (bRequireSeenOnceBeforeShift && !bHasBeenSeenOnce)
	{
		return false;
	}

	const bool bTargetState = !bIsShifted;
	ApplyVisualState(bTargetState);

	if (AnomalyKind == ESLAnomalyKind::DoorBehindShift)
	{
		if (ASLDoorActor* Door = ResolveTargetDoor())
		{
			if (!Door->bLocked)
			{
				Door->SetDoorOpenFraction(bTargetState ? DoorShiftFraction : 0.0f, false);
				if (GetWorld())
				{
					if (UGameInstance* GI = GetWorld()->GetGameInstance())
					{
						if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
						{
							Audio->PlaySpatialCue(GetWorld(), ESLProceduralSfx::DoorCreak, Door->GetActorLocation(), ViewerEyeLoc, 0.55f);
						}
					}
				}
			}
		}
	}

	++ShiftCount;
	UE_LOG(LogSecondLook, Log, TEXT("SL_ANOMALY_SHIFT: Id='%s' Kind=%d Shifted=%d Count=%d (ViewerDist=%.1fcm)"),
		*AnomalyId, static_cast<int32>(AnomalyKind), bIsShifted ? 1 : 0, ShiftCount,
		FVector::Dist(ViewerEyeLoc, GetActorLocation()));
	return true;
}

void ASLAnomalyProp::ResetAnomaly()
{
	bHasBeenSeenOnce = false;
	ApplyVisualState(false);
}
