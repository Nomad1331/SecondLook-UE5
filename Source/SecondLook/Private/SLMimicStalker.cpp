#include "SLMimicStalker.h"
#include "SLAudioEngine.h"
#include "SLDvrRecorder.h"
#include "SLGazePerceptionComponent.h"
#include "SLGameMode.h"
#include "SLInvestigationDirector.h"
#include "SLPlayerCharacter.h"
#include "SecondLook.h"

#include "Animation/AnimSequence.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

ASLMimicStalker::ASLMimicStalker()
{
	PrimaryActorTick.bCanEverTick = true;

	StalkerRoot = CreateDefaultSubobject<USceneComponent>(TEXT("StalkerRoot"));
	SetRootComponent(StalkerRoot);

	StalkerMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("StalkerMesh"));
	StalkerMesh->SetupAttachment(StalkerRoot);
	StalkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// SKM_SL_HollowGuest exports facing UE +Y; -90 deg aligns local face onto actor +X forward cleanly
	StalkerMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));

	Perception = CreateDefaultSubobject<USLGazePerceptionComponent>(TEXT("Perception"));
	Perception->TargetTraceOffset = FVector(0.0f, 0.0f, 118.0f);
}

void ASLMimicStalker::BeginPlay()
{
	Super::BeginPlay();
	RefreshHouseSpec();

	if (StalkerMesh)
	{
		// Always override serialized .umap subobject rotation so local +Y faces actor +X cleanly
		StalkerMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		if (!StalkerMesh->GetSkeletalMeshAsset())
		{
			if (USkeletalMesh* GuestMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/HollowGuest/SKM_SL_HollowGuest.SKM_SL_HollowGuest")))
			{
				StalkerMesh->SetSkeletalMeshAsset(GuestMesh);
			}
		}
		CachedIdleAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/HollowGuest/Anim_HG_Idle.Anim_HG_Idle"));
		CachedStalkAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/HollowGuest/Anim_HG_Stalk.Anim_HG_Stalk"));
		if (CachedIdleAnim)
		{
			StalkerMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			StalkerMesh->OverrideAnimationData(CachedIdleAnim, true, true);
			bPlayingStalkAnim = false;
		}
		if (Perception)
		{
			Perception->SetObservedPrimitive(StalkerMesh);
		}
	}
}

void ASLMimicStalker::RefreshHouseSpec()
{
	const FString SpecPath = FPaths::ProjectDir() / TEXT("RawAssets/house_layout_spec.json");
	if (!FSLHouseLayout::LoadFromFile(SpecPath, CachedHouseSpec))
	{
		CachedHouseSpec = FSLHouseLayout::GetDefaultHouseSpec();
	}
}

FSLMimicHabitWeights ASLMimicStalker::ComputeAdaptationWeights(const FSLHabitProfile& Profile)
{
	FSLMimicHabitWeights W;
	W.ClosetBiasWeight = FMath::Clamp(static_cast<float>(Profile.ClosetHideCount) * 0.25f, 0.0f, 1.0f);
	W.DarkStalkAggression = FMath::Clamp(Profile.DarknessWaitSec / 12.0f, 0.0f, 1.0f);
	W.PlaybackDistractWeight = FMath::Clamp(static_cast<float>(Profile.PlaybackScrubCount) * 0.20f, 0.0f, 1.0f);
	W.bShouldCheckClosetFirst = (Profile.ClosetHideCount >= 2 || W.ClosetBiasWeight >= 0.50f);

	if (W.bShouldCheckClosetFirst)
	{
		W.PreferredAmbushRoom = TEXT("Closet");
	}
	else if (W.PlaybackDistractWeight >= 0.40f || Profile.BacktrackCount >= 2)
	{
		W.PreferredAmbushRoom = TEXT("HallwayA");
	}
	else
	{
		W.PreferredAmbushRoom = TEXT("HallwayB");
	}
	return W;
}

void ASLMimicStalker::UpdatePerceptionFacts(
	const FVector& ViewerEyeLoc,
	const FVector& ViewerForward,
	bool bPlayerFlashlightOn,
	const AActor* ViewerActor,
	bool bEnforceRenderHistory)
{
	if (CachedHouseSpec.Rooms.Num() == 0)
	{
		RefreshHouseSpec();
	}

	const FVector StalkerChest = GetActorLocation() + FVector(0.0f, 0.0f, 118.0f);
	const FVector ToStalker = (StalkerChest - ViewerEyeLoc).GetSafeNormal();
	const FVector FwdNorm = ViewerForward.GetSafeNormal();
	Blackboard.DirectObserveDot = FVector::DotProduct(FwdNorm, ToStalker);
	Blackboard.DistanceToPlayerCm = FVector::Dist(ViewerEyeLoc, StalkerChest);

	const ESLObserveState Obs = Perception
		? Perception->ComputeTargetObserveState(GetWorld(), ViewerEyeLoc, ViewerForward, ViewerActor, bEnforceRenderHistory)
		: ESLObserveState::UnobservedShift;
	Blackboard.ObserveState = Obs;

	const bool bHasLOS = USLGazePerceptionComponent::HasClearLineOfSight(GetWorld(), ViewerEyeLoc, StalkerChest, ViewerActor, this);
	Blackboard.bLitByPlayerFlashlight = bPlayerFlashlightOn && bHasLOS && Blackboard.DirectObserveDot >= 0.72f && Blackboard.DistanceToPlayerCm <= 1800.0f;
	Blackboard.LastKnownPlayerLoc = ViewerEyeLoc;

	const FString PRoom = FSLHouseLayout::FindRoomContainingPoint(CachedHouseSpec, ViewerEyeLoc);
	if (!PRoom.IsEmpty()) Blackboard.PlayerRoomId = PRoom;
	const FString SRoom = FSLHouseLayout::FindRoomContainingPoint(CachedHouseSpec, GetActorLocation() + FVector(0.0f, 0.0f, 40.0f));
	if (!SRoom.IsEmpty()) Blackboard.StalkerRoomId = SRoom;
}

ESLMimicState ASLMimicStalker::DecideNextState(bool bPlayerScrubbingDvr) const
{
	// Core horror invariant: immediate zero-delay freeze whenever directly observed OR lit by flashlight!
	if (Blackboard.ObserveState == ESLObserveState::DirectObserve || Blackboard.bLitByPlayerFlashlight)
	{
		return ESLMimicState::ObserveFreeze;
	}

	// Peripheral guard holds current non-freeze posture cleanly without popping closer on screen edge
	if (Blackboard.ObserveState == ESLObserveState::PeripheralGuard)
	{
		return (CurrentState == ESLMimicState::Retreat) ? ESLMimicState::Retreat : ESLMimicState::ObserveFreeze;
	}

	if (TimeInStateSec < StateHysteresisSec && CurrentState != ESLMimicState::ObserveFreeze)
	{
		return CurrentState;
	}

	// If ClosetCamper habit triggers and stalker is adjacent or hunting, bias toward CornerAmbush on Closet!
	if (AdaptationWeights.bShouldCheckClosetFirst && Blackboard.PlayerRoomId == TEXT("Closet"))
	{
		return ESLMimicState::CornerAmbush;
	}

	if (bPlayerScrubbingDvr && Blackboard.DistanceToPlayerCm <= 900.0f)
	{
		return (Blackboard.DistanceToPlayerCm <= 420.0f) ? ESLMimicState::BreathMimic : ESLMimicState::UncannyLurk;
	}

	if (Blackboard.DistanceToPlayerCm <= 400.0f && Blackboard.PlayerRoomId != Blackboard.StalkerRoomId)
	{
		return ESLMimicState::BreathMimic;
	}

	if (Blackboard.DistanceToPlayerCm > 260.0f)
	{
		return (AdaptationWeights.bShouldCheckClosetFirst && AdaptationWeights.DarkStalkAggression < 0.3f && Blackboard.StalkerRoomId == TEXT("HallwayB"))
			? ESLMimicState::CornerAmbush
			: ESLMimicState::UncannyLurk;
	}

	return ESLMimicState::DormantObserve;
}

void ASLMimicStalker::TransitionToState(ESLMimicState NextState)
{
	if (NextState == CurrentState)
	{
		return;
	}
	CurrentState = NextState;
	TimeInStateSec = 0.0f;

	if (NextState == ESLMimicState::CornerAmbush)
	{
		BuildWaypointsToRoom(AdaptationWeights.PreferredAmbushRoom);
	}
	else if (NextState == ESLMimicState::UncannyLurk)
	{
		BuildWaypointsToRoom(Blackboard.PlayerRoomId);
	}
	else if (NextState == ESLMimicState::Retreat)
	{
		const FString SafeAnchor = (Blackboard.PlayerRoomId == TEXT("FloodedBasement")) ? TEXT("HallwayB") : TEXT("Study");
		BuildWaypointsToRoom(SafeAnchor);
	}
	else
	{
		WaypointQueue.Reset();
	}
}

void ASLMimicStalker::BuildWaypointsToRoom(const FString& TargetRoomId)
{
	if (CachedHouseSpec.Rooms.Num() == 0)
	{
		RefreshHouseSpec();
	}
	FSLHouseLayout::FindShortestDoorwayPath(CachedHouseSpec, Blackboard.StalkerRoomId, TargetRoomId, WaypointQueue);
}

void ASLMimicStalker::SteerAlongWaypoints(float DeltaTime, float SpeedCmPerSec)
{
	if (SpeedCmPerSec <= 0.0f || DeltaTime <= 0.0f || WaypointQueue.Num() == 0)
	{
		return;
	}

	const FVector Cur = GetActorLocation();
	FVector Target = WaypointQueue[0];
	FVector ToTarget = Target - Cur;
	const float StepMax = SpeedCmPerSec * DeltaTime;
	const float AdvanceRadius = FMath::Max(24.0f, StepMax + 2.0f);

	if (ToTarget.Size2D() <= AdvanceRadius && FMath::Abs(ToTarget.Z) <= 60.0f)
	{
		WaypointQueue.RemoveAt(0);
		if (WaypointQueue.Num() == 0) return;
		Target = WaypointQueue[0];
		ToTarget = Target - Cur;
	}

	const FVector MoveDir = ToTarget.GetSafeNormal();
	if (!MoveDir.IsNearlyZero())
	{
		const FVector Delta = MoveDir * FMath::Min(StepMax, ToTarget.Size());
		SetActorLocation(Cur + Delta);
		LastTickMoveDelta = Delta;

		FRotator LookRot = FVector(MoveDir.X, MoveDir.Y, 0.0f).Rotation();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), LookRot, DeltaTime, 6.0f));
	}
}

void ASLMimicStalker::StepStalkerAI(
	float DeltaTime,
	const FVector& ViewerEyeLoc,
	const FVector& ViewerForward,
	bool bPlayerFlashlightOn,
	bool bPlayerScrubbingDvr,
	const FSLHabitProfile& HabitProfile,
	const AActor* ViewerActor,
	bool bEnforceRenderHistory)
{
	LastTickMoveDelta = FVector::ZeroVector;
	TimeInStateSec += FMath::Max(0.0f, DeltaTime);
	AdaptationWeights = ComputeAdaptationWeights(HabitProfile);

	PerceptionTimerSec -= FMath::Max(0.0f, DeltaTime);
	const bool bMovingTowardsPlayer = (CurrentState == ESLMimicState::UncannyLurk || CurrentState == ESLMimicState::CornerAmbush);
	if (PerceptionTimerSec <= 0.0f || bMovingTowardsPlayer)
	{
		PerceptionTimerSec = 0.16f; // Immediate stare-freeze trace while advancing; ~6 Hz when stationary
		UpdatePerceptionFacts(ViewerEyeLoc, ViewerForward, bPlayerFlashlightOn, ViewerActor, bEnforceRenderHistory);
	}

	const ESLMimicState Decided = DecideNextState(bPlayerScrubbingDvr);
	TransitionToState(Decided);

	// Double-check stare-freeze hard guard BEFORE moving a single millimeter
	if (CurrentState == ESLMimicState::ObserveFreeze || Blackboard.bLitByPlayerFlashlight || Blackboard.ObserveState != ESLObserveState::UnobservedShift)
	{
		UncannyTiltDeg = FMath::FInterpTo(UncannyTiltDeg, 11.0f, DeltaTime, 5.0f);
		if (StalkerMesh)
		{
			StalkerMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, UncannyTiltDeg));
			if (bPlayingStalkAnim && CachedIdleAnim)
			{
				StalkerMesh->OverrideAnimationData(CachedIdleAnim, true, true);
				bPlayingStalkAnim = false;
			}
		}
		return;
	}

	UncannyTiltDeg = FMath::FInterpTo(UncannyTiltDeg, 0.0f, DeltaTime, 6.0f);
	if (StalkerMesh)
	{
		StalkerMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, UncannyTiltDeg));
		const bool bWantsStalk = (CurrentState == ESLMimicState::UncannyLurk || CurrentState == ESLMimicState::CornerAmbush || CurrentState == ESLMimicState::Retreat);
		if (bWantsStalk != bPlayingStalkAnim)
		{
			if (UAnimSequence* TargetAnim = bWantsStalk ? CachedStalkAnim.Get() : CachedIdleAnim.Get())
			{
				StalkerMesh->OverrideAnimationData(TargetAnim, true, true);
				bPlayingStalkAnim = bWantsStalk;
			}
		}
	}

	if (CurrentState == ESLMimicState::UncannyLurk || CurrentState == ESLMimicState::CornerAmbush)
	{
		if (WaypointQueue.Num() == 0)
		{
			BuildWaypointsToRoom(CurrentState == ESLMimicState::CornerAmbush ? AdaptationWeights.PreferredAmbushRoom : Blackboard.PlayerRoomId);
		}
		const float AggroSpeed = UnseenAdvanceSpeedCmPerSec * (1.0f + AdaptationWeights.DarkStalkAggression * 0.35f);
		SteerAlongWaypoints(DeltaTime, AggroSpeed);

		// Ambush catch only triggers behind player / within tight proximity while unseen
		if (FVector::Dist(GetActorLocation() + FVector(0.0f, 0.0f, 92.0f), ViewerEyeLoc) <= 95.0f && GetWorld())
		{
			if (USLInvestigationDirector* Campaign = GetWorld()->GetSubsystem<USLInvestigationDirector>())
			{
				Campaign->TriggerStalkerCatch();
			}
		}
	}
	else if (CurrentState == ESLMimicState::Retreat)
	{
		SteerAlongWaypoints(DeltaTime, RetreatSpeedCmPerSec);
	}
	else if (CurrentState == ESLMimicState::BreathMimic)
	{
		AudioMimicCooldownSec -= FMath::Max(0.0f, DeltaTime);
		if (AudioMimicCooldownSec <= 0.0f)
		{
			AudioMimicCooldownSec = 2.4f;
			++MimicAudioCuesEmitted;
			if (GetWorld())
			{
				if (UGameInstance* GI = GetWorld()->GetGameInstance())
				{
					if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
					{
						Audio->PlaySpatialCue(GetWorld(), ESLProceduralSfx::FootstepWood, GetActorLocation(), ViewerEyeLoc, 0.55f);
					}
				}
			}
		}
	}
}

void ASLMimicStalker::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World) return;

	const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(World));
	if (GM && GM->IsMenuOverlayActive()) return;

	const ASLPlayerCharacter* Player = Cast<ASLPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
	if (!Player) return;

	FVector EyeLoc = Player->GetActorLocation() + FVector(0.0f, 0.0f, 68.0f);
	FRotator EyeRot = Player->GetActorRotation();
	if (const APlayerController* PC = Cast<APlayerController>(Player->GetController()))
	{
		PC->GetPlayerViewPoint(EyeLoc, EyeRot);
	}

	const bool bScrub = (Player->DvrRecorder && Player->DvrRecorder->bIsScrubbing);
	const FSLHabitProfile Profile = GM ? GM->SaveState.HabitProfile : FSLHabitProfile();
	StepStalkerAI(DeltaTime, EyeLoc, EyeRot.Vector(), Player->bFlashlightOn, bScrub, Profile, Player, true);
}

void ASLMimicStalker::ResetStalker(const FVector& SpawnLoc, const FRotator& SpawnRot)
{
	SetActorLocationAndRotation(SpawnLoc, SpawnRot);
	if (StalkerMesh)
	{
		StalkerMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	}
	WaypointQueue.Reset();
	CurrentState = ESLMimicState::DormantObserve;
	TimeInStateSec = 1.0f;
	PerceptionTimerSec = 0.0f;
	LastTickMoveDelta = FVector::ZeroVector;
	MimicAudioCuesEmitted = 0;
}

bool ASLMimicStalker::ValidateFreezeInvariant(float ObserveDot, bool bLitByFlashlight, float ActualMovedDistanceCm, FString& OutError)
{
	if ((ObserveDot > 0.70f || bLitByFlashlight) && ActualMovedDistanceCm > 0.5f)
	{
		OutError = FString::Printf(
			TEXT("KNOWN-BAD-RED: Mimic moved %.2fcm while observed (dot=%.2f lit=%d)!"),
			ActualMovedDistanceCm, ObserveDot, bLitByFlashlight ? 1 : 0);
		return false;
	}
	OutError.Reset();
	return true;
}
