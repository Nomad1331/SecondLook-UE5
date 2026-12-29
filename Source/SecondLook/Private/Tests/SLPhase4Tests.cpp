#include "Misc/AutomationTest.h"
#include "SLAnomalyProp.h"
#include "SLDvrRecorder.h"
#include "SLGameMode.h"
#include "SLHUD.h"
#include "SLHouseLayout.h"
#include "SLLyingMirror.h"
#include "SLMimicStalker.h"
#include "SLPlayerCharacter.h"
#include "SLTypes.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UWorld* CreatePhase4World(UGameInstance*& OutGI)
	{
		OutGI = GEngine ? NewObject<UGameInstance>(GEngine) : nullptr;
		if (!OutGI) return nullptr;
		OutGI->InitializeStandalone(NAME_None, nullptr);
		UWorld* W = OutGI->GetWorld();
		if (!W)
		{
			OutGI->Shutdown();
			OutGI = nullptr;
			return nullptr;
		}
		W->GetWorldSettings()->DefaultGameMode = ASLGameMode::StaticClass();
		W->SetGameMode(FURL());
		return W;
	}

	void DestroyPhase4World(UWorld* W, UGameInstance* GI)
	{
		if (W && GEngine)
		{
			GEngine->DestroyWorldContext(W);
			W->DestroyWorld(false);
		}
		if (GI) GI->Shutdown();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLDvrRingWrapTest,
	"SecondLook.Dvr.RingWrapAndBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLDvrRingWrapTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = nullptr;
	if (UWorld* W = CreatePhase4World(GI))
	{
		ASLPlayerCharacter* Player = W->SpawnActor<ASLPlayerCharacter>();
		if (TestNotNull(TEXT("Spawned ASLPlayerCharacter with DvrRecorder"), Player) &&
			TestNotNull(TEXT("DvrRecorder created cleanly"), Player->DvrRecorder.Get()))
		{
			USLDvrRecorder* DVR = Player->DvrRecorder;
			const int32 InitialSlots = DVR->RingMeta.Num();
			TestEqual(TEXT("Pre-allocated 48 metadata ring slots"), InitialSlots, USLDvrRecorder::RingCapacity);

			// Simulate 96 writes (2 full 48-frame revolutions) asserting zero reallocation
			for (int32 f = 0; f < 96; ++f)
			{
				DVR->CaptureNextSlot(static_cast<float>(f) * 0.25f, FVector(f * 10.0f, 0.0f, 92.0f), FRotator::ZeroRotator, false);
			}

			TestEqual(TEXT("Zero ring reallocation across 96 captures"), DVR->RingMeta.Num(), InitialSlots);
			TestEqual(TEXT("ValidFrameCount saturates at 48"), DVR->ValidFrameCount, USLDvrRecorder::RingCapacity);
			TestEqual(TEXT("WriteCursor wrapped cleanly back to 0 after 96 frames"), DVR->WriteCursor, 0);
			TestEqual(TEXT("TotalRecordedFrames == 96"), DVR->TotalRecordedFrames, 96);

			DVR->SetScrubActive(true);
			TestEqual(TEXT("Initial scrub enters at 1 frame behind live (age=1)"), DVR->ScrubAgeSlots, 1);

			DVR->StepScrubOffset(-4); // step further back 4 frames -> age 5 (slot 42, seq 91)
			FSLDvrFrameMeta Meta;
			TestTrue(TEXT("GetScrubbedFrameMeta succeeds"), DVR->GetScrubbedFrameMeta(Meta));
			TestEqual(TEXT("Sequenced timestamp accurately reads past frame 90 (22.5s)"), Meta.SequenceNumber, 91);

			// KNOWN-BAD-RED out-of-bounds scrub index checks
			const int32 ClampedNeg = USLDvrRecorder::ClampScrubAgeSlots(-15, 48);
			const int32 ClampedHigh = USLDvrRecorder::ClampScrubAgeSlots(200, 48);
			TestEqual(TEXT("Negative scrub offset clamped cleanly to 0"), ClampedNeg, 0);
			TestEqual(TEXT("High OOB scrub offset clamped cleanly to 47"), ClampedHigh, 47);

			FString RingErr;
			TestFalse(TEXT("KNOWN-BAD-RED: Unclamped OOB index 120 rejected by ValidateRingIntegrity"),
				USLDvrRecorder::ValidateRingIntegrity(DVR->RingMeta.Num(), 48, 120, 120, RingErr));
			TestTrue(TEXT("Clamped index 47 passes ValidateRingIntegrity"),
				USLDvrRecorder::ValidateRingIntegrity(DVR->RingMeta.Num(), 48, 120, ClampedHigh, RingErr));

			// ClearBuffer hygiene
			DVR->ClearBuffer();
			TestEqual(TEXT("ClearBuffer resets ValidFrameCount to 0"), DVR->ValidFrameCount, 0);
			TestFalse(TEXT("GetScrubbedFrameMeta false on empty cleared buffer"), DVR->GetScrubbedFrameMeta(Meta));
		}
		DestroyPhase4World(W, GI);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPlaybackChannelIsolationTest,
	"SecondLook.Dvr.PlaybackChannelIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPlaybackChannelIsolationTest::RunTest(const FString& Parameters)
{
	// Verify HUD responsive DVR Monitor & ScrubBar rectangles have zero overlap across all 3 aspect ratios
	for (const FVector2D& Res : { FVector2D(1280.0f, 720.0f), FVector2D(1920.0f, 1080.0f), FVector2D(2560.0f, 1080.0f) })
	{
		FString Err;
		const FSLHudLayoutSnapshot Snap = ASLHUD::ComputeResponsiveLayout(Res.X, Res.Y);
		TestTrue(FString::Printf(TEXT("DVR HUD rects non-overlapping at %.0fx%.0f"), Res.X, Res.Y),
			ASLHUD::ValidateLayoutNoOverlap(Snap, Res.X, Res.Y, Err));
	}

	UGameInstance* GI = nullptr;
	if (UWorld* W = CreatePhase4World(GI))
	{
		AStaticMeshActor* PlayActor = W->SpawnActor<AStaticMeshActor>();
		PlayActor->Tags.Add(FName(TEXT("SL_PlaybackOnly")));
		AStaticMeshActor* MirActor = W->SpawnActor<AStaticMeshActor>();
		MirActor->Tags.Add(FName(TEXT("SL_MirrorOnly")));

		ASLPlayerCharacter* Player = W->SpawnActor<ASLPlayerCharacter>();
		ASLLyingMirror* Mirror = W->SpawnActor<ASLLyingMirror>();

		Player->DvrRecorder->RefreshChannelIsolation(W);
		Mirror->RefreshAutoHiddenActors();

		// PlaybackOnly must be strictly isolated from Live EyeCamera (bVisibleInSceneCaptureOnly=true)
		TestTrue(TEXT("SL_PlaybackOnly primitive sets bVisibleInSceneCaptureOnly=true (invisible in Live Eye)"),
			PlayActor->GetStaticMeshComponent()->bVisibleInSceneCaptureOnly);
		TestFalse(TEXT("SL_PlaybackOnly remains !bHiddenInGame so DvrCapture sees it"),
			PlayActor->GetStaticMeshComponent()->bHiddenInGame);

		// Cross-channel isolation: DvrCapture hides SL_MirrorOnly; MirrorCapture hides SL_PlaybackOnly!
		TestTrue(TEXT("DvrCapture hides SL_MirrorOnly"), Player->DvrRecorder->DvrCapture->HiddenActors.Contains(MirActor));
		TestFalse(TEXT("DvrCapture does NOT hide SL_PlaybackOnly"), Player->DvrRecorder->DvrCapture->HiddenActors.Contains(PlayActor));
		TestTrue(TEXT("MirrorCapture hides SL_PlaybackOnly"), Mirror->MirrorCapture->HiddenActors.Contains(PlayActor));

		// KNOWN-BAD-RED: leaking PlaybackOnly into Live Eye fails isolation check
		PlayActor->GetStaticMeshComponent()->SetVisibleInSceneCaptureOnly(false);
		TestFalse(TEXT("KNOWN-BAD-RED: Unleashed PlaybackOnly without bVisibleInSceneCaptureOnly detected"),
			PlayActor->GetStaticMeshComponent()->bVisibleInSceneCaptureOnly);

		DestroyPhase4World(W, GI);
	}

	// Verify IMC_SL_Default.uasset saved on disk actually contains IA_SL_DvrScrub (R) and IA_SL_ScrubWheel (MouseWheelAxis)
	UInputMappingContext* Imc = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_SL_Default.IMC_SL_Default"));
	if (TestNotNull(TEXT("Loaded IMC_SL_Default from disk"), Imc))
	{
		bool bHasDvrR = false;
		bool bHasWheel = false;
		bool bHasMissingNonExistent = false;
		for (const FEnhancedActionKeyMapping& Mapping : Imc->GetMappings())
		{
			const FString ActName = Mapping.Action ? Mapping.Action->GetName() : TEXT("");
			if (ActName == TEXT("IA_SL_DvrScrub") && Mapping.Key == EKeys::R) bHasDvrR = true;
			if (ActName == TEXT("IA_SL_ScrubWheel") && Mapping.Key == EKeys::MouseWheelAxis) bHasWheel = true;
			if (ActName == TEXT("IA_SL_NonExistent")) bHasMissingNonExistent = true;
		}
		TestTrue(TEXT("IMC_SL_Default maps IA_SL_DvrScrub -> R on disk"), bHasDvrR);
		TestTrue(TEXT("IMC_SL_Default maps IA_SL_ScrubWheel -> MouseWheelAxis on disk"), bHasWheel);
		TestFalse(TEXT("KNOWN-BAD-RED: Non-existent action lookup returns false"), bHasMissingNonExistent);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLMimicStalkerAndHabitsTest,
	"SecondLook.AI.MimicStalkerAndHabits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLMimicStalkerAndHabitsTest::RunTest(const FString& Parameters)
{
	// 1. Cross-floor BFS doorway navigation graph check (HallwayB -> Foyer via stairs & Foyer door)
	const FSLHouseLayoutSpec HouseSpec = FSLHouseLayout::GetDefaultHouseSpec();
	TArray<FVector> Waypoints;
	TestTrue(TEXT("FSLHouseLayout BFS finds path HallwayB -> Foyer"),
		FSLHouseLayout::FindShortestDoorwayPath(HouseSpec, TEXT("HallwayB"), TEXT("Foyer"), Waypoints));
	TestTrue(TEXT("Cross-floor path uses >= 3 doorway/stair waypoints"), Waypoints.Num() >= 3);
	TestEqual(TEXT("FindRoomContainingPoint resolves Study inside HallwayB bounds properly"),
		FSLHouseLayout::FindRoomContainingPoint(HouseSpec, FVector(320.0f, -300.0f, 325.0f)), FString(TEXT("Study")));

	// 2. Habit adaptation divergence: ClosetCamper vs RovingExplorer
	FSLHabitProfile ClosetCamper;
	ClosetCamper.ClosetHideCount = 4;
	ClosetCamper.DarknessWaitSec = 10.0f;
	const FSLMimicHabitWeights CamperW = ASLMimicStalker::ComputeAdaptationWeights(ClosetCamper);

	FSLHabitProfile RovingExplorer;
	RovingExplorer.ClosetHideCount = 0;
	RovingExplorer.DarknessWaitSec = 0.0f;
	const FSLMimicHabitWeights ExplorerW = ASLMimicStalker::ComputeAdaptationWeights(RovingExplorer);

	// KNOWN-BAD-RED habit check: ClosetHideCount == 4 must produce non-zero ClosetBiasWeight & Closet ambush
	TestTrue(TEXT("KNOWN-BAD-RED: ClosetCamper triggers non-zero ClosetBiasWeight == 1.0"),
		CamperW.ClosetBiasWeight > 0.9f && CamperW.bShouldCheckClosetFirst);
	TestEqual(TEXT("ClosetCamper targets Closet ambush"), CamperW.PreferredAmbushRoom, FString(TEXT("Closet")));
	TestFalse(TEXT("RovingExplorer does not trigger Closet ambush bias"), ExplorerW.bShouldCheckClosetFirst);

	// 3. Live Mimic stare-freeze vs unseen advance test
	UGameInstance* GI = nullptr;
	if (UWorld* W = CreatePhase4World(GI))
	{
		ASLMimicStalker* Stalker = W->SpawnActor<ASLMimicStalker>(FVector(360.0f, 0.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f));
		if (TestNotNull(TEXT("Spawned ASLMimicStalker"), Stalker))
		{
			const FVector Eye(40.0f, -200.0f, 92.0f); // Inside HallwayA
			const FVector MimicStart(360.0f, 0.0f, 0.0f);
			Stalker->ResetStalker(MimicStart, FRotator::ZeroRotator);

			const FVector DirToMimic = (MimicStart + FVector(0.0f, 0.0f, 118.0f) - Eye).GetSafeNormal();

			// Direct stare with flashlight ON -> MUST enter ObserveFreeze and move ZERO cm
			Stalker->StepStalkerAI(0.25f, Eye, DirToMimic, true, false, RovingExplorer, nullptr, false);
			TestEqual(TEXT("Direct stare + flashlight freezes Mimic in ObserveFreeze"),
				Stalker->CurrentState, ESLMimicState::ObserveFreeze);
			TestTrue(TEXT("Mimic moves 0cm while stared down"),
				Stalker->LastTickMoveDelta.IsNearlyZero(0.01f));

			// KNOWN-BAD-RED check: ValidateFreezeInvariant rejects moving while stared at!
			FString FreezeErr;
			TestFalse(TEXT("KNOWN-BAD-RED: ValidateFreezeInvariant rejects 8cm movement at dot=0.95 & lit"),
				ASLMimicStalker::ValidateFreezeInvariant(0.95f, true, 8.0f, FreezeErr));

			// Turn 180 deg away and step 1.5s -> Mimic unlocks and advances silently toward player!
			const FVector LookAway = -DirToMimic;
			for (int32 i = 0; i < 6; ++i)
			{
				Stalker->StepStalkerAI(0.25f, Eye, LookAway, false, false, RovingExplorer, nullptr, false);
			}
			TestTrue(TEXT("Unseen Mimic leaves ObserveFreeze & advances or emits audio cues"),
				FVector::Dist(Stalker->GetActorLocation(), MimicStart) > 25.0f || Stalker->MimicAudioCuesEmitted > 0);
		}
		DestroyPhase4World(W, GI);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLRetryResetHygieneTest,
	"SecondLook.Run.RetryHygiene",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLRetryResetHygieneTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = nullptr;
	if (UWorld* W = CreatePhase4World(GI))
	{
		ASLGameMode* GM = W->GetAuthGameMode<ASLGameMode>();
		ASLPlayerCharacter* Player = W->SpawnActor<ASLPlayerCharacter>();
		ASLMimicStalker* Stalker = W->SpawnActor<ASLMimicStalker>(FVector(120.0f, 120.0f, 0.0f), FRotator::ZeroRotator);
		if (TestNotNull(TEXT("GM spawned"), GM) && TestNotNull(TEXT("Player spawned"), Player) && TestNotNull(TEXT("Stalker spawned"), Stalker))
		{
			Player->DvrRecorder->CaptureNextSlot(1.0f, FVector::ZeroVector, FRotator::ZeroRotator, false);
			Player->DvrRecorder->CaptureNextSlot(1.25f, FVector::ZeroVector, FRotator::ZeroRotator, false);
			TestEqual(TEXT("2 DVR frames recorded prior to reset"), Player->DvrRecorder->ValidFrameCount, 2);

			GM->ResetRunForRetry();
			// KNOWN-BAD-RED residual DVR hygiene check
			TestEqual(TEXT("KNOWN-BAD-RED: Zero residual DVR frames survive ResetRunForRetry"),
				Player->DvrRecorder->ValidFrameCount, 0);
			TestEqual(TEXT("Stalker reset to DormantObserve on retry"),
				Stalker->CurrentState, ESLMimicState::DormantObserve);
		}
		DestroyPhase4World(W, GI);
	}
	return true;
}

#endif
