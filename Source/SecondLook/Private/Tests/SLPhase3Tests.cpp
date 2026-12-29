#include "Misc/AutomationTest.h"
#include "SLAnomalyProp.h"
#include "SLDoorActor.h"
#include "SLGameMode.h"
#include "SLGazePerceptionComponent.h"
#include "SLLyingMirror.h"
#include "SLPerceptionDirector.h"
#include "SLPlayerCharacter.h"
#include "SLTypes.h"

#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UWorld* CreatePhase3TestWorld(UGameInstance*& OutTempGI)
	{
		OutTempGI = GEngine ? NewObject<UGameInstance>(GEngine) : nullptr;
		if (!OutTempGI) return nullptr;
		OutTempGI->InitializeStandalone(NAME_None, nullptr);

		UWorld* W = OutTempGI->GetWorld();
		if (!W)
		{
			OutTempGI->Shutdown();
			OutTempGI = nullptr;
			return nullptr;
		}
		W->GetWorldSettings()->DefaultGameMode = ASLGameMode::StaticClass();
		W->SetGameMode(FURL());
		return W;
	}

	void DestroyPhase3TestWorld(UWorld* W, UGameInstance* TempGI)
	{
		if (W && GEngine)
		{
			GEngine->DestroyWorldContext(W);
			W->DestroyWorld(false);
		}
		if (TempGI)
		{
			TempGI->Shutdown();
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLObserverLockTest,
	"SecondLook.Perception.ObserverLock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLObserverLockTest::RunTest(const FString& Parameters)
{
	const FVector Eye(0.0f, 0.0f, 160.0f);
	const FVector Fwd(1.0f, 0.0f, 0.0f);
	const FVector Ahead(300.0f, 0.0f, 160.0f);
	const FVector Peripheral(120.0f, 260.0f, 160.0f); // dot ~ 0.419 (inside 0.25..0.616 guard)
	const FVector Behind(-250.0f, 0.0f, 160.0f);

	const ESLObserveState DirectState = USLGazePerceptionComponent::EvaluateObserverState(Eye, Fwd, Ahead, true, true);
	TestEqual(TEXT("Direct stare (dot=1.0) returns DirectObserve"), DirectState, ESLObserveState::DirectObserve);
	TestFalse(TEXT("KNOWN-BAD-RED: DirectObserve blocks mutation"), USLGazePerceptionComponent::CanSafelyMutate(DirectState));

	const ESLObserveState GuardState = USLGazePerceptionComponent::EvaluateObserverState(Eye, Fwd, Peripheral, true, true);
	TestEqual(TEXT("Peripheral glance (0.25<=dot<0.616) holds PeripheralGuard"), GuardState, ESLObserveState::PeripheralGuard);
	TestFalse(TEXT("KNOWN-BAD-RED: PeripheralGuard blocks mutation"), USLGazePerceptionComponent::CanSafelyMutate(GuardState));

	const ESLObserveState UnseenRear = USLGazePerceptionComponent::EvaluateObserverState(Eye, Fwd, Behind, true, true);
	TestEqual(TEXT("Behind player returns UnobservedShift"), UnseenRear, ESLObserveState::UnobservedShift);
	TestTrue(TEXT("Unobserved rear allows mutation"), USLGazePerceptionComponent::CanSafelyMutate(UnseenRear));

	const ESLObserveState WallBlocked = USLGazePerceptionComponent::EvaluateObserverState(Eye, Fwd, Ahead, false, true);
	TestEqual(TEXT("Line-of-sight occluded ahead returns UnobservedShift"), WallBlocked, ESLObserveState::UnobservedShift);

	const ESLObserveState NotRendered = USLGazePerceptionComponent::EvaluateObserverState(Eye, Fwd, Ahead, true, false);
	TestEqual(TEXT("Unrendered actor returns UnobservedShift"), NotRendered, ESLObserveState::UnobservedShift);

	// Live world LOS + wall occlusion + KNOWN-BAD-RED invariant flag test
	UGameInstance* TempGI = nullptr;
	if (UWorld* TestWorld = CreatePhase3TestWorld(TempGI))
	{
		ASLAnomalyProp* Prop = TestWorld->SpawnActor<ASLAnomalyProp>(Ahead, FRotator::ZeroRotator);
		if (TestNotNull(TEXT("Spawned ASLAnomalyProp"), Prop))
		{
			TestFalse(TEXT("KNOWN-BAD-RED: Watched direct gaze blocks TryShiftWhileUnobserved"),
				Prop->TryShiftWhileUnobserved(Eye, Fwd, nullptr, false));
			TestEqual(TEXT("BlockedWhileWatchedCount incremented"), Prop->BlockedWhileWatchedCount, 1);

			// Deliberately set unsafe bypass flag -> ValidateSafetyInvariant MUST fail & block shift
			AddExpectedErrorPlain(TEXT("violates ObserverLock invariant"), EAutomationExpectedErrorFlags::Contains, 1);
			Prop->bAllowSwapWhileWatched = true;
			FString Err;
			TestFalse(TEXT("KNOWN-BAD-RED: bAllowSwapWhileWatched=true fails ValidateSafetyInvariant"),
				Prop->ValidateSafetyInvariant(Err));
			TestFalse(TEXT("Unsafe anomaly blocked even when rotated away"),
				Prop->TryShiftWhileUnobserved(Eye, FVector(-1.0f, 0.0f, 0.0f), nullptr, false));

			// Restore safety flag & test wall LOS occlusion cleanly
			Prop->bAllowSwapWhileWatched = false;
			if (AStaticMeshActor* Wall = TestWorld->SpawnActor<AStaticMeshActor>(FVector(150.0f, 0.0f, 160.0f), FRotator::ZeroRotator))
			{
				if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
				{
					Wall->GetStaticMeshComponent()->SetStaticMesh(Cube);
					Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
					Wall->SetActorScale3D(FVector(0.2f, 3.0f, 3.0f));
				}
				const ESLObserveState OccludedState = Prop->Perception->ComputeTargetObserveState(TestWorld, Eye, Fwd, nullptr, false);
				TestEqual(TEXT("Physical wall between camera and prop resolves to UnobservedShift"), OccludedState, ESLObserveState::UnobservedShift);
			}
		}
		DestroyPhase3TestWorld(TestWorld, TempGI);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLAnomalyPropAndNavTest,
	"SecondLook.Perception.AnomalyPropAndNav",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLAnomalyPropAndNavTest::RunTest(const FString& Parameters)
{
	UGameInstance* TempGI = nullptr;
	if (UWorld* TestWorld = CreatePhase3TestWorld(TempGI))
	{
		ASLDoorActor* Door = TestWorld->SpawnActor<ASLDoorActor>(FVector(-250.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		Door->DoorId = TEXT("D_TestBehind");
		Door->bLocked = false;

		ASLAnomalyProp* ChairProp = TestWorld->SpawnActor<ASLAnomalyProp>(FVector(320.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		ChairProp->AnomalyId = TEXT("Test_Chair");
		ChairProp->AnomalyKind = ESLAnomalyKind::FurnitureDisplacement;
		ChairProp->ShiftedRelativeOffset = FVector(0.0f, 65.0f, 0.0f);
		ChairProp->ShiftedRelativeRot = FRotator(0.0f, 145.0f, 0.0f);
		ChairProp->MaxAllowedShiftCm = 140.0f;

		ASLAnomalyProp* DoorProp = TestWorld->SpawnActor<ASLAnomalyProp>(FVector(-250.0f, 0.0f, 90.0f), FRotator::ZeroRotator);
		DoorProp->AnomalyId = TEXT("Test_DoorShift");
		DoorProp->AnomalyKind = ESLAnomalyKind::DoorBehindShift;
		DoorProp->TargetDoorId = TEXT("D_TestBehind");
		DoorProp->DoorShiftFraction = 0.72f;

		const FVector Eye(0.0f, 0.0f, 160.0f);
		// Look West (-X) -> Chair (+X) is unseen, Door (-X) is watched!
		TestTrue(TEXT("Looking West shifts unseen Chair"), ChairProp->TryShiftWhileUnobserved(Eye, FVector(-1.0f, 0.0f, 0.0f), nullptr, false));
		TestTrue(TEXT("Chair bIsShifted is true"), ChairProp->bIsShifted);
		TestFalse(TEXT("KNOWN-BAD-RED: Watched behind-door stays closed while looked at"), DoorProp->TryShiftWhileUnobserved(Eye, FVector(-1.0f, 0.0f, 0.0f), nullptr, false));
		TestFalse(TEXT("Door remains closed while watched"), Door->bIsOpen);

		// Look East (+X) -> Door (-X) is behind player -> shifts open cleanly!
		TestTrue(TEXT("Looking East triggers DoorBehindShift cleanly"), DoorProp->TryShiftWhileUnobserved(Eye, FVector(1.0f, 0.0f, 0.0f), nullptr, false));
		TestTrue(TEXT("Door opened via unseen DoorBehindShift"), Door->bIsOpen);

		// KNOWN-BAD-RED nav clearance check (> MaxAllowedShiftCm rejected)
		ChairProp->ResetAnomaly();
		ChairProp->ShiftedRelativeOffset = FVector(340.0f, 0.0f, 0.0f);
		FString NavErr;
		TestFalse(TEXT("KNOWN-BAD-RED: Unsafe 340cm displacement fails ValidateNavClearance"), ChairProp->ValidateNavClearance(TestWorld, NavErr));
		TestFalse(TEXT("Nav-unsafe displacement blocked from shifting"), ChairProp->TryShiftWhileUnobserved(Eye, FVector(-1.0f, 0.0f, 0.0f), nullptr, false));

		// Verify bRequireSeenOnceBeforeShift gate prevents premature mutation before player lays eyes on prop
		ChairProp->ShiftedRelativeOffset = FVector(0.0f, 65.0f, 0.0f);
		ChairProp->bRequireSeenOnceBeforeShift = true;
		TestFalse(TEXT("Unseen-until-observed prop does not mutate before first glance"),
			ChairProp->TryShiftWhileUnobserved(Eye, FVector(-1.0f, 0.0f, 0.0f), nullptr, false));
		TestFalse(TEXT("Glancing directly at prop records bHasBeenSeenOnce without popping"),
			ChairProp->TryShiftWhileUnobserved(Eye, FVector(1.0f, 0.0f, 0.0f), nullptr, false));
		TestTrue(TEXT("bHasBeenSeenOnce set after direct view"), ChairProp->bHasBeenSeenOnce);
		TestTrue(TEXT("Looking away AFTER first view shifts prop cleanly"),
			ChairProp->TryShiftWhileUnobserved(Eye, FVector(-1.0f, 0.0f, 0.0f), nullptr, false));

		// Verify DoorBehindShift binds linked DoorLeafMesh as ObservedPrimitive cleanly when PropMesh is empty
		DoorProp->BindObservedTarget();
		TestEqual(TEXT("DoorBehindShift resolved DoorLeafMesh onto Perception OverrideObservedPrimitive"),
			DoorProp->Perception->OverrideObservedPrimitive.Get(), static_cast<UPrimitiveComponent*>(Door->DoorLeafMesh.Get()));
		TestEqual(TEXT("DoorBehindShift directly watched with bEnforceRenderHistory=true locks to DirectObserve"),
			DoorProp->Perception->ComputeTargetObserveState(TestWorld, Eye, FVector(-1.0f, 0.0f, 0.0f), nullptr, true),
			ESLObserveState::DirectObserve);

		DestroyPhase3TestWorld(TestWorld, TempGI);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLLyingMirrorBudgetTest,
	"SecondLook.Perception.LyingMirrorBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLLyingMirrorBudgetTest::RunTest(const FString& Parameters)
{
	UGameInstance* TempGI = nullptr;
	if (UWorld* TestWorld = CreatePhase3TestWorld(TempGI))
	{
		// Place mirror at (0, 500, 160) yaw -90 -> MirrorRoot Forward = (0, -1, 0) pointing South into room
		ASLLyingMirror* Mirror = TestWorld->SpawnActor<ASLLyingMirror>(FVector(0.0f, 500.0f, 160.0f), FRotator(0.0f, -90.0f, 0.0f));
		if (TestNotNull(TEXT("Spawned ASLLyingMirror"), Mirror))
		{
			TestFalse(TEXT("MirrorCapture bCaptureEveryFrame strictly false"), Mirror->MirrorCapture->bCaptureEveryFrame);
			TestFalse(TEXT("MirrorCapture bCaptureOnMovement strictly false"), Mirror->MirrorCapture->bCaptureOnMovement);
			TestTrue(TEXT("CaptureSize <= 512"), Mirror->CaptureSize <= 512);

			FString Reason;
			const FVector CloseEye(0.0f, 300.0f, 160.0f); // 200cm South of mirror
			TestTrue(TEXT("Facing mirror within 700cm is eligible"),
				Mirror->EvaluateCaptureEligibility(CloseEye, FVector(0.0f, 1.0f, 0.0f), Reason));
			TestFalse(TEXT("Looking away from mirror is NOT eligible"),
				Mirror->EvaluateCaptureEligibility(CloseEye, FVector(0.0f, -1.0f, 0.0f), Reason));

			const FVector FarEye(0.0f, -350.0f, 160.0f); // 850cm away (> 700cm)
			TestFalse(TEXT("Distance 850cm > 700cm budget cap skips mirror capture"),
				Mirror->EvaluateCaptureEligibility(FarEye, FVector(0.0f, 1.0f, 0.0f), Reason));
			TestFalse(TEXT("CaptureMirrorFrameIfEligible skips beyond 700cm"),
				Mirror->CaptureMirrorFrameIfEligible(FarEye, FVector(0.0f, 1.0f, 0.0f), 0.1f));

			// MirrorOnly tag isolation verification
			if (AStaticMeshActor* Figure = TestWorld->SpawnActor<AStaticMeshActor>(FVector(0.0f, 200.0f, 100.0f), FRotator::ZeroRotator))
			{
				Figure->Tags.Add(FName(TEXT("SL_MirrorOnly")));
				const int32 Isolated = USLPerceptionDirector::EnforceMirrorOnlyIsolation(TestWorld);
				TestEqual(TEXT("EnforceMirrorOnlyIsolation tagged 1 MirrorOnly primitive"), Isolated, 1);
				TestTrue(TEXT("MirrorOnly primitive set bVisibleInSceneCaptureOnly=true"),
					Figure->GetStaticMeshComponent()->bVisibleInSceneCaptureOnly);
				TestFalse(TEXT("MirrorOnly primitive remains !bHiddenInGame so mirror captures it"),
					Figure->GetStaticMeshComponent()->bHiddenInGame);
			}
		}

		// KNOWN-BAD-RED negative budget guards
		FString BudgetErr;
		TestFalse(TEXT("KNOWN-BAD-RED: bCaptureEveryFrame=true rejected"),
			ASLLyingMirror::ValidateBudgetCompliance(true, 512, 512, 300.0f, true, BudgetErr));
		TestFalse(TEXT("KNOWN-BAD-RED: 2048x2048 resolution rejected"),
			ASLLyingMirror::ValidateBudgetCompliance(false, 2048, 2048, 300.0f, true, BudgetErr));
		TestFalse(TEXT("KNOWN-BAD-RED: capture at 850cm (>800cm) rejected"),
			ASLLyingMirror::ValidateBudgetCompliance(false, 512, 512, 850.0f, true, BudgetErr));
		TestTrue(TEXT("Valid 512x512 gated config passes compliance"),
			ASLLyingMirror::ValidateBudgetCompliance(false, 512, 512, 850.0f, false, BudgetErr));

		DestroyPhase3TestWorld(TestWorld, TempGI);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLDirectorPacingTest,
	"SecondLook.Perception.DirectorPacing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLDirectorPacingTest::RunTest(const FString& Parameters)
{
	FString Err;
	TestFalse(TEXT("KNOWN-BAD-RED: Cooldown 1.2s (< 2.0s floor) rejected"), USLPerceptionDirector::ValidateCooldownFloor(1.2f, Err));
	TestTrue(TEXT("Cooldown 2.5s passes floor check"), USLPerceptionDirector::ValidateCooldownFloor(2.5f, Err));

	UGameInstance* TempGI = nullptr;
	if (UWorld* TestWorld = CreatePhase3TestWorld(TempGI))
	{
		USLPerceptionDirector* Director = TestWorld->GetSubsystem<USLPerceptionDirector>();
		if (TestNotNull(TEXT("WorldSubsystem USLPerceptionDirector active"), Director))
		{
			Director->ResetDirectorState();
			Director->SetActLevel(1);
			const float CdAct1 = Director->GetEffectiveCooldownSeconds();
			Director->SetActLevel(4);
			const float CdAct4 = Director->GetEffectiveCooldownSeconds();
			TestTrue(TEXT("Act 4 tightens cooldown safely above 2.0s floor"),
				CdAct4 < CdAct1 && CdAct4 >= USLPerceptionDirector::HardMinCooldownFloorSec);

			// Spawn 2 unseen anomalies behind player
			ASLAnomalyProp* A1 = TestWorld->SpawnActor<ASLAnomalyProp>(FVector(300.0f, 0.0f, 160.0f), FRotator::ZeroRotator);
			A1->AnomalyId = TEXT("DirProp1");
			ASLAnomalyProp* A2 = TestWorld->SpawnActor<ASLAnomalyProp>(FVector(340.0f, 40.0f, 160.0f), FRotator::ZeroRotator);
			A2->AnomalyId = TEXT("DirProp2");

			const FVector Eye(0.0f, 0.0f, 160.0f);
			const FVector LookAway(-1.0f, 0.0f, 0.0f);

			TestTrue(TEXT("First anomaly triggers cleanly after initial readiness"),
				Director->TickDirector(0.5f, Eye, LookAway, nullptr, false));
			TestEqual(TEXT("MajorShiftsTriggered == 1"), Director->MajorShiftsTriggered, 1);

			// KNOWN-BAD-RED anti-spam check: 1.0s later (< 2.0s cooldown), second anomaly MUST NOT trigger!
			TestFalse(TEXT("KNOWN-BAD-RED: Second major anomaly blocked within < 2.0s cooldown"),
				Director->TickDirector(1.0f, Eye, LookAway, nullptr, false));
			TestEqual(TEXT("MajorShiftsTriggered still 1"), Director->MajorShiftsTriggered, 1);

			// Advance past effective cooldown -> second anomaly triggers cleanly
			TestTrue(TEXT("Second anomaly fires cleanly once cooldown expires"),
				Director->TickDirector(3.0f, Eye, LookAway, nullptr, false));
			TestEqual(TEXT("MajorShiftsTriggered == 2"), Director->MajorShiftsTriggered, 2);
		}
		DestroyPhase3TestWorld(TestWorld, TempGI);
	}
	return true;
}

#endif
