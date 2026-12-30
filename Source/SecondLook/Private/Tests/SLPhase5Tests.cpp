#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SLAnomalyProp.h"
#include "SLAudioEngine.h"
#include "SLDoorActor.h"
#include "SLDvrRecorder.h"
#include "SLEvidenceActor.h"
#include "SLGameMode.h"
#include "SLHUD.h"
#include "SLInvestigationDirector.h"
#include "SLMimicStalker.h"
#include "SLPlayerCharacter.h"
#include "SLSaveSystem.h"
#include "SLTypes.h"

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/PlatformTime.h"

namespace
{
	UWorld* CreatePhase5World(UGameInstance*& OutGI)
	{
		OutGI = GEngine ? NewObject<UGameInstance>(GEngine) : nullptr;
		if (!OutGI) return nullptr;
		OutGI->InitializeStandalone(NAME_None, nullptr);
		UWorld* W = OutGI->GetWorld();
		if (W)
		{
			W->GetWorldSettings()->DefaultGameMode = ASLGameMode::StaticClass();
			W->SetGameMode(FURL());
		}
		return W;
	}

	void DestroyPhase5World(UWorld* W, UGameInstance* GI)
	{
		if (W && GEngine)
		{
			GEngine->DestroyWorldContext(W);
			W->DestroyWorld(false);
		}
		if (GI)
		{
			GI->Shutdown();
		}
	}

	ASLEvidenceActor* SpawnEvidence(
		UWorld* W,
		const FString& Id,
		int32 MinAct,
		int32 UnlocksAct,
		bool bSecret,
		bool bReqSensor,
		const FString& Title)
	{
		ASLEvidenceActor* Ev = W->SpawnActor<ASLEvidenceActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Ev)
		{
			Ev->EvidenceId = Id;
			Ev->MinRequiredAct = MinAct;
			Ev->UnlocksAct = UnlocksAct;
			Ev->bIsSecretClue = bSecret;
			Ev->bRequiresSensorInspection = bReqSensor;
			Ev->PromptTitle = Title;
			Ev->NoteBody = FString::Printf(TEXT("Clue body ({CODE}) -> %s"), *Id);
		}
		return Ev;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLSeedDeterminismAndDivergenceTest,
	"SecondLook.Campaign.SeedDeterminismAndDivergence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLSeedDeterminismAndDivergenceTest::RunTest(const FString& Parameters)
{
	const FSLRunSeedPlan Plan101A = USLInvestigationDirector::GenerateSeedPlan(101);
	const FSLRunSeedPlan Plan101B = USLInvestigationDirector::GenerateSeedPlan(101);
	const FSLRunSeedPlan Plan202  = USLInvestigationDirector::GenerateSeedPlan(202);

	TestTrue(TEXT("Identical seed 101 yields deterministic RunSeedPlan"), Plan101A.EqualsPlan(Plan101B));

	FString SolvErr;
	TestTrue(TEXT("Seed 101 clue graph solvable cleanly via connected house doorways"),
		USLInvestigationDirector::VerifySeedSolvability(Plan101A, SolvErr));
	if (!SolvErr.IsEmpty()) AddError(SolvErr);

	TestTrue(TEXT("Seed 202 clue graph solvable cleanly via connected house doorways"),
		USLInvestigationDirector::VerifySeedSolvability(Plan202, SolvErr));
	if (!SolvErr.IsEmpty()) AddError(SolvErr);

	FString DivErr;
	TestTrue(TEXT("Seed 101 vs Seed 202 diverge measurably across rooms/codes"),
		USLInvestigationDirector::VerifySeedsDiverge(Plan101A, Plan202, DivErr));
	if (!DivErr.IsEmpty()) AddError(DivErr);

	// KNOWN-BAD-RED: Duplicate identical seed plans must fail divergence validator
	FString RedErr;
	TestFalse(TEXT("KNOWN-BAD-RED: Identical clue placement fails divergence validator"),
		USLInvestigationDirector::VerifySeedsDiverge(Plan101A, Plan101B, RedErr));
	TestTrue(TEXT("KNOWN-BAD-RED diagnostic cites identical clue plans"), RedErr.Contains(TEXT("identical clue plans")));

	// Live UWorld Seed Relocation Check: Seed 101 vs Seed 202 MUST physically relocate actors/ambush/portraits in world!
	UGameInstance* GI = nullptr;
	UWorld* W = CreatePhase5World(GI);
	if (TestNotNull(TEXT("Live seed relocation world"), W))
	{
		USLInvestigationDirector* Campaign = W->GetSubsystem<USLInvestigationDirector>();
		ASLEvidenceActor* Ev1 = SpawnEvidence(W, TEXT("Ev_Act1_Breaker"), 1, 2, false, false, TEXT("Breaker"));
		ASLEvidenceActor* Ev2 = SpawnEvidence(W, TEXT("Ev_Act2_Ledger"),  2, 3, false, false, TEXT("Ledger"));
		ASLEvidenceActor* EvS = SpawnEvidence(W, TEXT("Ev_Secret_ReelTape"), 1, 1, true, false, TEXT("Secret"));
		ASLMimicStalker* Stalker = W->SpawnActor<ASLMimicStalker>(FVector::ZeroVector, FRotator::ZeroRotator);

		TArray<ASLAnomalyProp*> Portraits;
		for (int32 i = 0; i < 3; ++i)
		{
			ASLAnomalyProp* P = W->SpawnActor<ASLAnomalyProp>(FVector(105.0f, -180.0f + i * 180.0f, 165.0f), FRotator::ZeroRotator);
			if (P)
			{
				P->AnomalyId = FString::Printf(TEXT("Portrait_%d"), i);
				P->AnomalyKind = ESLAnomalyKind::PortraitSwap;
				Portraits.Add(P);
			}
		}

		Campaign->ResetCampaign(101);
		const FVector Loc1_101 = Ev1->GetActorLocation();
		const FVector Loc2_101 = Ev2->GetActorLocation();
		const FVector LocS_101 = EvS->GetActorLocation();
		const FVector Stalker_101 = Stalker->GetActorLocation();

		Campaign->ResetCampaign(202);
		const FVector Loc1_202 = Ev1->GetActorLocation();
		const FVector Loc2_202 = Ev2->GetActorLocation();
		const FVector LocS_202 = EvS->GetActorLocation();
		const FVector Stalker_202 = Stalker->GetActorLocation();

		TestTrue(TEXT("Live Ev_Act1 matches Seed 202 anchor"),
			Loc1_202.Equals(USLInvestigationDirector::GetRoomClueAnchor(Plan202.Act1ClueRoom, false), 1.0f));
		TestTrue(TEXT("Live Ev_Act2 matches Seed 202 anchor"),
			Loc2_202.Equals(USLInvestigationDirector::GetRoomClueAnchor(Plan202.Act2ClueRoom, false), 1.0f));

		const bool bAnyWorldDiff =
			!Loc1_101.Equals(Loc1_202, 10.0f) ||
			!Loc2_101.Equals(Loc2_202, 10.0f) ||
			!LocS_101.Equals(LocS_202, 10.0f) ||
			!Stalker_101.Equals(Stalker_202, 10.0f);
		TestTrue(TEXT("KNOWN-BAD-RED: Changing seed physically relocates live clues & Mimic ambush in UWorld"), bAnyWorldDiff);

		int32 HighPriorityCount = 0;
		for (const ASLAnomalyProp* P : Portraits)
		{
			if (P && P->DirectorPriority == 25) ++HighPriorityCount;
		}
		TestEqual(TEXT("Seed selects one haunted portrait at priority 25"), HighPriorityCount, 1);

		DestroyPhase5World(W, GI);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLSaveResumeAndEndingPersistenceTest,
	"SecondLook.Campaign.SaveResumeAndEndingPersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLSaveResumeAndEndingPersistenceTest::RunTest(const FString& Parameters)
{
	FSLSaveState Orig;
	Orig.RunSeed = 777;
	Orig.CurrentAct = 3;
	Orig.EvidenceKeysFound = 3;
	Orig.SecretCluesFound = 1;
	Orig.RunsCompleted = 4;
	Orig.LastEnding = ESLGameEnding::UncannyDoubt_Secret;
	Orig.bLockdownDisarmed = false;
	Orig.bResumeSavedRun = true;
	Orig.CollectedEvidenceIds = { TEXT("Ev_Act1_Breaker"), TEXT("Ev_Act2_Ledger"), TEXT("Ev_Secret_ReelTape") };
	Orig.HabitProfile.ClosetHideCount = 3;

	const FString Json = FSLSaveSystem::SerializeToJson(Orig);
	FSLSaveState Restored;
	TestTrue(TEXT("Serialize/Deserialize Phase 5 save state"), FSLSaveSystem::DeserializeFromJson(Json, Restored));
	TestEqual(TEXT("Preserves SecretCluesFound"), Restored.SecretCluesFound, 1);
	TestEqual(TEXT("Preserves RunsCompleted"), Restored.RunsCompleted, 4);
	TestEqual(TEXT("Preserves LastEnding"), Restored.LastEnding, ESLGameEnding::UncannyDoubt_Secret);
	TestEqual(TEXT("Preserves bResumeSavedRun"), Restored.bResumeSavedRun, true);
	TestEqual(TEXT("Preserves CollectedEvidenceIds count"), Restored.CollectedEvidenceIds.Num(), 3);
	TestTrue(TEXT("Preserves Ev_Act2_Ledger ID"), Restored.CollectedEvidenceIds.Contains(TEXT("Ev_Act2_Ledger")));

	// KNOWN-BAD-RED: Bad JSON / unsupported version rejects cleanly
	FSLSaveState Untouched = Orig;
	TestFalse(TEXT("KNOWN-BAD-RED: Rejects future schema save cleanly"),
		FSLSaveSystem::DeserializeFromJson(TEXT("{\"version\":999,\"run_seed\":1}"), Untouched));
	TestEqual(TEXT("Failed parse preserves caller RunSeed"), Untouched.RunSeed, 777);

	// Verify RestoreFromSaveState in standalone UWorld resumes Act 3 & marks collected actors instead of wiping to Act 1
	UGameInstance* GI = nullptr;
	if (UWorld* W = CreatePhase5World(GI))
	{
		USLInvestigationDirector* Campaign = W->GetSubsystem<USLInvestigationDirector>();
		ASLEvidenceActor* Ev1 = SpawnEvidence(W, TEXT("Ev_Act1_Breaker"), 1, 2, false, false, TEXT("Breaker"));
		ASLEvidenceActor* Ev2 = SpawnEvidence(W, TEXT("Ev_Act2_Ledger"),  2, 3, false, false, TEXT("Ledger"));
		ASLEvidenceActor* Ev3 = SpawnEvidence(W, TEXT("Ev_Act3_DvrCipher"), 3, 4, false, true, TEXT("Cipher"));

		Campaign->RestoreFromSaveState(Restored);
		TestEqual(TEXT("Continue restores Act == 3 instead of resetting to 1"), Campaign->CurrentAct, 3);
		TestEqual(TEXT("Continue restores SeedPlan.Seed == 777"), Campaign->SeedPlan.Seed, 777);
		TestEqual(TEXT("Continue restores SecretCluesFound == 1"), Campaign->SecretCluesFound, 1);
		TestTrue(TEXT("Ev1 remains collected after Continue"), Ev1->bCollected);
		TestTrue(TEXT("Ev2 remains collected after Continue"), Ev2->bCollected);
		TestFalse(TEXT("Ev3 remains uncollected after Continue"), Ev3->bCollected);

		DestroyPhase5World(W, GI);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLMultiActProgressionAndEndingsTest,
	"SecondLook.Campaign.MultiActProgressionAndEndings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLMultiActProgressionAndEndingsTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = nullptr;
	UWorld* W = CreatePhase5World(GI);
	if (!TestNotNull(TEXT("Phase5 standalone world"), W)) return false;

	ASLGameMode* GM = W->GetAuthGameMode<ASLGameMode>();
	ASLPlayerCharacter* Player = W->SpawnActor<ASLPlayerCharacter>();
	USLInvestigationDirector* Campaign = W->GetSubsystem<USLInvestigationDirector>();
	ASLDoorActor* FrontFalseExit = W->SpawnActor<ASLDoorActor>(FVector(-350.0f, -550.0f, 0.0f), FRotator::ZeroRotator);
	ASLDoorActor* BasementExit = W->SpawnActor<ASLDoorActor>(FVector(-350.0f, 534.0f, -300.0f), FRotator::ZeroRotator);

	if (TestNotNull(TEXT("GM"), GM) && TestNotNull(TEXT("Player"), Player) && TestNotNull(TEXT("Campaign"), Campaign) &&
		TestNotNull(TEXT("FrontDoor"), FrontFalseExit) && TestNotNull(TEXT("BasementExit"), BasementExit))
	{
		FrontFalseExit->DoorId = TEXT("Front_FalseExit");
		FrontFalseExit->bLocked = true;
		BasementExit->DoorId = TEXT("Door_True_BasementExit");
		BasementExit->bLocked = true;

		ASLEvidenceActor* Ev1 = SpawnEvidence(W, TEXT("Ev_Act1_Breaker"), 1, 2, false, false, TEXT("Breaker"));
		ASLEvidenceActor* Ev2 = SpawnEvidence(W, TEXT("Ev_Act2_Ledger"),  2, 3, false, false, TEXT("Ledger"));
		ASLEvidenceActor* Ev3 = SpawnEvidence(W, TEXT("Ev_Act3_DvrCipher"),  3, 4, false, true,  TEXT("Cipher"));
		ASLEvidenceActor* EvS = SpawnEvidence(W, TEXT("Ev_Secret_ReelTape"),  1, 1, true,  false, TEXT("Secret"));

		Campaign->ResetCampaign(501);
		TestEqual(TEXT("Starts cleanly at Act 1"), Campaign->CurrentAct, 1);

		// KNOWN-BAD-RED: Trying to short-circuit Act 4 basement exit in Act 1 fails
		FString Msg;
		TestEqual(TEXT("KNOWN-BAD-RED: Basement exit sealed before Act 4"),
			Campaign->TryAttemptExit(TEXT("Door_True_BasementExit"), Msg), ESLGameEnding::None);

		TestTrue(TEXT("Act 1 collects cleanly"), Ev1->InteractCollect(Player, Msg));
		TestEqual(TEXT("Act == 2"), Campaign->CurrentAct, 2);

		TestTrue(TEXT("Act 2 collects cleanly"), Ev2->InteractCollect(Player, Msg));
		TestEqual(TEXT("Act == 3"), Campaign->CurrentAct, 3);

		// KNOWN-BAD-RED: Act 3 cipher MUST require Cam [RMB] or DVR [R] sensor inspection first!
		TestFalse(TEXT("KNOWN-BAD-RED: Act 3 cipher rejected without sensor inspection"),
			Ev3->InteractCollect(Player, Msg));
		TestEqual(TEXT("Still Act 3 before sensor inspection"), Campaign->CurrentAct, 3);

		Player->SetEvidenceCamRaised(true);
		TestTrue(TEXT("bHasUsedSensorThisRun flagged after raising cam"), Player->bHasUsedSensorThisRun);
		Player->SetEvidenceCamRaised(false);

		TestTrue(TEXT("Act 3 cipher accepted after sensor verification"), Ev3->InteractCollect(Player, Msg));
		TestEqual(TEXT("Act == 4"), Campaign->CurrentAct, 4);
		TestTrue(TEXT("bLockdownDisarmed true"), Campaign->bLockdownDisarmed);

		// Ending Branch A: Deceived_Loop when taking unlocked bait Front_FalseExit
		TestEqual(TEXT("KNOWN-BAD-RED: Front_FalseExit traps player into Deceived_Loop"),
			Campaign->TryAttemptExit(TEXT("Front_FalseExit"), Msg), ESLGameEnding::Deceived_Loop);

		// Reset & cleanly run to Truth_Escaped (no secret tape)
		GM->ResetRunForRetry();
		Ev1->InteractCollect(Player, Msg);
		Ev2->InteractCollect(Player, Msg);
		Player->SetEvidenceCamRaised(true);
		Player->SetEvidenceCamRaised(false);
		Ev3->InteractCollect(Player, Msg);
		TestEqual(TEXT("True Basement Exit delivers Ending I Truth_Escaped"),
			Campaign->TryAttemptExit(TEXT("Door_True_BasementExit"), Msg), ESLGameEnding::Truth_Escaped);

		// Reset & cleanly run with SecretReelTape -> UncannyDoubt_Secret
		GM->ResetRunForRetry();
		Ev1->InteractCollect(Player, Msg);
		EvS->InteractCollect(Player, Msg);
		Ev2->InteractCollect(Player, Msg);
		Player->SetEvidenceCamRaised(true);
		Player->SetEvidenceCamRaised(false);
		Ev3->InteractCollect(Player, Msg);
		TestEqual(TEXT("True Basement Exit + Secret Tape delivers Ending II UncannyDoubt_Secret"),
			Campaign->TryAttemptExit(TEXT("Door_True_BasementExit"), Msg), ESLGameEnding::UncannyDoubt_Secret);

		// Reset & verify Stalker Catch -> Assimilated_Caught
		GM->ResetRunForRetry();
		Campaign->TriggerStalkerCatch();
		TestEqual(TEXT("Stalker catch delivers Assimilated_Caught ending"),
			Campaign->ActiveEnding, ESLGameEnding::Assimilated_Caught);
	}

	DestroyPhase5World(W, GI);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPlaythroughSoakAndRetryCyclesTest,
	"SecondLook.Campaign.PlaythroughSoakAndRetryCycles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPlaythroughSoakAndRetryCyclesTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = nullptr;
	UWorld* W = CreatePhase5World(GI);
	if (!TestNotNull(TEXT("Soak standalone world"), W)) return false;

	ASLGameMode* GM = W->GetAuthGameMode<ASLGameMode>();
	ASLPlayerCharacter* Player = W->SpawnActor<ASLPlayerCharacter>();
	ASLMimicStalker* Stalker = W->SpawnActor<ASLMimicStalker>(FVector(120.0f, 120.0f, 0.0f), FRotator::ZeroRotator);
	ASLEvidenceActor* Ev1 = SpawnEvidence(W, TEXT("Soak_Ev1"), 1, 2, false, false, TEXT("SoakBreaker"));
	ASLEvidenceActor* EvSec = SpawnEvidence(W, TEXT("Soak_Secret"), 1, 1, true, false, TEXT("SoakSecret"));
	USLInvestigationDirector* Campaign = W->GetSubsystem<USLInvestigationDirector>();

	if (TestNotNull(TEXT("GM"), GM) && TestNotNull(TEXT("Player"), Player) &&
		TestNotNull(TEXT("Stalker"), Stalker) && TestNotNull(TEXT("Campaign"), Campaign))
	{
		const double StartSec = FPlatformTime::Seconds();
		for (int32 Cycle = 0; Cycle < 5; ++Cycle)
		{
			FString Dummy;
			Player->SetEvidenceCamRaised(true);
			Player->SetEvidenceCamRaised(false);
			Player->ToggleCrouchStealth();
			Player->DvrRecorder->CaptureNextSlot(static_cast<float>(Cycle) + 0.5f, FVector::ZeroVector, FRotator::ZeroRotator, false);
			Player->DvrRecorder->CaptureNextSlot(static_cast<float>(Cycle) + 0.75f, FVector::ZeroVector, FRotator::ZeroRotator, false);
			TestTrue(TEXT("Collect evidence before GameOver"), Ev1->InteractCollect(Player, Dummy));
			TestTrue(TEXT("Collect secret before GameOver"), EvSec->InteractCollect(Player, Dummy));
			Campaign->TriggerStalkerCatch();
			TestEqual(TEXT("Caught triggers ending"), Campaign->ActiveEnding, ESLGameEnding::Assimilated_Caught);

			GM->ResetRunForRetry();

			TestEqual(TEXT("DVR buffer cleared across soak retry"), Player->DvrRecorder->ValidFrameCount, 0);
			TestEqual(TEXT("Campaign Act reset to 1"), Campaign->CurrentAct, 1);
			TestEqual(TEXT("Campaign SecretCluesFound reset to 0"), Campaign->SecretCluesFound, 0);
			TestEqual(TEXT("SaveState SecretCluesFound reset to 0"), GM->SaveState.SecretCluesFound, 0);
			TestEqual(TEXT("Ending cleared cleanly"), Campaign->ActiveEnding, ESLGameEnding::None);
			TestFalse(TEXT("Evidence actor reset cleanly"), Ev1->bCollected);
			TestFalse(TEXT("Secret actor reset cleanly"), EvSec->bCollected);
			TestFalse(TEXT("Sensor usage reset cleanly"), Player->bHasUsedSensorThisRun);
			TestFalse(TEXT("Crouch stance reset cleanly"), Player->bIsCrouchedStealth);
			TestTrue(TEXT("Walk speed reset to 210 after crouch"),
				FMath::IsNearlyEqual(Player->GetCharacterMovement()->MaxWalkSpeed, 210.0f, 0.5f));
			TestTrue(TEXT("Capsule height reset to 88 after crouch"),
				FMath::IsNearlyEqual(Player->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 88.0f, 0.5f));
			TestEqual(TEXT("Stalker reset to DormantObserve"), Stalker->CurrentState, ESLMimicState::DormantObserve);
		}
		const double ElapsedSec = FPlatformTime::Seconds() - StartSec;
		TestTrue(TEXT("5 consecutive GameOver -> Reset cycles complete well under 1.5s budget"), ElapsedSec < 1.5);
	}

	DestroyPhase5World(W, GI);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLMainMenuAndEndingLayoutsTest,
	"SecondLook.UI.MainMenuAndEndingLayouts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLMainMenuAndEndingLayoutsTest::RunTest(const FString& Parameters)
{
	struct FResCase { float W; float H; };
	const FResCase Resolutions[] = { { 1280.0f, 720.0f }, { 1920.0f, 1080.0f }, { 2560.0f, 1080.0f } };
	const int32 ButtonCounts[] = { 1, 2, 4, 5 };

	for (const FResCase& R : Resolutions)
	{
		for (int32 Count : ButtonCounts)
		{
			TArray<FString> Ids, Labels;
			for (int32 i = 0; i < Count; ++i)
			{
				Ids.Add(FString::Printf(TEXT("Btn_%d"), i));
				Labels.Add(FString::Printf(TEXT("BUTTON ACTION %d"), i));
			}
			const FSLHudLayoutSnapshot Snap = ASLHUD::ComputeMenuVariantLayout(R.W, R.H, Count, Ids, Labels);
			FString Err;
			TestTrue(FString::Printf(TEXT("Menu variant (%d btns) valid with 0 overlaps at %.0fx%.0f"), Count, R.W, R.H),
				ASLHUD::ValidateLayoutNoOverlap(Snap, R.W, R.H, Err));
			if (!Err.IsEmpty()) AddError(Err);
		}
	}

	UGameInstance* GI = nullptr;
	UWorld* W = CreatePhase5World(GI);
	if (TestNotNull(TEXT("UI test world"), W))
	{
		ASLGameMode* GM = W->GetAuthGameMode<ASLGameMode>();
		USLInvestigationDirector* Campaign = W->GetSubsystem<USLInvestigationDirector>();
		ASLHUD* Hud = W->SpawnActor<ASLHUD>();
		if (TestNotNull(TEXT("GM"), GM) && TestNotNull(TEXT("Campaign"), Campaign) && TestNotNull(TEXT("Hud"), Hud))
		{
			GM->bIsMainMenu = true;
			TArray<FString> MainIds = { TEXT("NewInvestigation"), TEXT("Controls"), TEXT("QuitGame") };
			if (GM->HasSavedProgress())
			{
				MainIds.Insert(TEXT("ContinueInvestigation"), 1);
			}
			const FSLHudLayoutSnapshot MainSnap = ASLHUD::ComputeMenuVariantLayout(1920.0f, 1080.0f, MainIds.Num(), MainIds, MainIds);
			const int32 ControlsIdx = MainIds.Find(TEXT("Controls"));
			TestTrue(TEXT("Controls click opens Main Menu brief"),
				Hud->HandleMenuClick(MainSnap.MenuButtons[ControlsIdx].Rect.GetCenter(), FVector2D(1920.0f, 1080.0f)));
			TestTrue(TEXT("bShowControlsOverlay == true"), GM->bShowControlsOverlay);

			GM->bIsMainMenu = false;
			GM->bShowControlsOverlay = false;
			Campaign->TriggerStalkerCatch();
			TestTrue(TEXT("Menu overlay active on Assimilated_Caught ending"), GM->IsMenuOverlayActive());
			const TArray<FString> EndIds = { TEXT("RetryRun"), TEXT("ReturnMainMenu") };
			const FSLHudLayoutSnapshot EndSnap = ASLHUD::ComputeMenuVariantLayout(1920.0f, 1080.0f, 2, EndIds, EndIds);
			TestTrue(TEXT("Retry click succeeds during Ending screen"),
				Hud->HandleMenuClick(EndSnap.MenuButtons[0].Rect.GetCenter(), FVector2D(1920.0f, 1080.0f)));
			TestEqual(TEXT("Ending reset cleanly to None after Retry click"), Campaign->ActiveEnding, ESLGameEnding::None);
		}
		DestroyPhase5World(W, GI);
	}

	// Verify HeartbeatPulse procedural audio stays peak-normalized without clipping (-1 dBTP)
	TArray<int16> BeatPcm;
	int32 PeakAbs = 0;
	TestTrue(TEXT("HeartbeatPulse synthesizes cleanly"),
		USLAudioEngine::SynthesizeSfxPcm16(ESLProceduralSfx::HeartbeatPulse, BeatPcm, PeakAbs, false));
	TestTrue(TEXT("HeartbeatPulse procedural PCM valid & headroom-limited"),
		BeatPcm.Num() > 4000 && PeakAbs > 1000 && PeakAbs <= 29500);

	return true;
}

#endif
