#include "SLInvestigationDirector.h"
#include "SLAnomalyProp.h"
#include "SLDoorActor.h"
#include "SLEvidenceActor.h"
#include "SLGameMode.h"
#include "SLHouseLayout.h"
#include "SLMimicStalker.h"
#include "SLPerceptionDirector.h"
#include "SecondLook.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

void USLInvestigationDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(&InWorld)))
	{
		if (GM->SaveState.bResumeSavedRun && GM->HasSavedProgress())
		{
			RestoreFromSaveState(GM->SaveState);
			return;
		}
		ResetCampaign(GM->SaveState.RunSeed);
		return;
	}
	ResetCampaign(1049);
}

FSLRunSeedPlan USLInvestigationDirector::GenerateSeedPlan(int32 InSeed)
{
	FRandomStream Rng(InSeed);
	FSLRunSeedPlan Plan;
	Plan.Seed = InSeed;

	// Generate deterministic 3-digit non-trivial code
	const int32 D1 = Rng.RandRange(1, 9);
	const int32 D2 = ((D1 + Rng.RandRange(1, 7)) % 9) + 1;
	const int32 D3 = ((D2 + Rng.RandRange(1, 7)) % 9) + 1;
	Plan.BreakerCode = FString::Printf(TEXT("%d-%d-%d"), D1, D2, D3);

	const TCHAR* Act1Candidates[] = { TEXT("LivingRoom"), TEXT("Kitchen"), TEXT("Dining") };
	const TCHAR* Act2Candidates[] = { TEXT("Study"), TEXT("MasterBedroom"), TEXT("Bathroom") };
	const TCHAR* SecretCandidates[] = { TEXT("Closet"), TEXT("HallwayB"), TEXT("Study") };
	const TCHAR* AmbushCandidates[] = { TEXT("HallwayB"), TEXT("HallwayA"), TEXT("LivingRoom") };

	Plan.Act1ClueRoom = Act1Candidates[Rng.RandRange(0, 2)];
	Plan.Act2ClueRoom = Act2Candidates[Rng.RandRange(0, 2)];
	Plan.Act3ClueRoom = TEXT("FloodedBasement");
	Plan.SecretTapeRoom = SecretCandidates[Rng.RandRange(0, 2)];
	Plan.PrimaryAmbushRoom = AmbushCandidates[Rng.RandRange(0, 2)];
	Plan.HauntedPortraitVariant = Rng.RandRange(0, 2);
	return Plan;
}

FVector USLInvestigationDirector::GetRoomClueAnchor(const FString& RoomId, bool bIsSecretOffset)
{
	if (RoomId == TEXT("LivingRoom"))      return FVector(-320.0f, 210.0f, 58.5f);
	if (RoomId == TEXT("Kitchen"))         return FVector(528.0f, 496.0f, 95.5f);
	if (RoomId == TEXT("Dining"))          return FVector(90.0f, 415.0f, 79.5f);
	if (RoomId == TEXT("Study"))           return bIsSecretOffset ? FVector(355.0f, -432.0f, 399.5f) : FVector(305.0f, -432.0f, 399.5f);
	if (RoomId == TEXT("MasterBedroom"))   return FVector(-545.0f, 75.0f, 387.5f);
	if (RoomId == TEXT("Bathroom"))        return FVector(396.0f, 504.0f, 408.0f);
	if (RoomId == TEXT("Closet"))          return FVector(-350.0f, -340.0f, 390.0f);
	if (RoomId == TEXT("HallwayB"))        return FVector(-20.0f, 460.0f, 378.5f);
	if (RoomId == TEXT("FloodedBasement")) return FVector(-140.0f, 120.0f, -222.0f);
	if (RoomId == TEXT("HallwayA"))        return FVector(10.0f, 40.0f, 2.5f);
	return FVector(0.0f, 0.0f, 2.5f);
}

FVector USLInvestigationDirector::GetRoomAmbushSpawn(const FString& RoomId)
{
	if (RoomId == TEXT("HallwayA"))   return FVector(10.0f, 40.0f, 0.0f);
	if (RoomId == TEXT("LivingRoom")) return FVector(-350.0f, 200.0f, 0.0f);
	return FVector(40.0f, 180.0f, 320.0f); // HallwayB default
}

bool USLInvestigationDirector::VerifySeedSolvability(const FSLRunSeedPlan& Plan, FString& OutError)
{
	const FSLHouseLayoutSpec HouseSpec = FSLHouseLayout::GetDefaultHouseSpec();
	TArray<FVector> Path;
	if (!FSLHouseLayout::FindShortestDoorwayPath(HouseSpec, TEXT("Foyer"), Plan.Act1ClueRoom, Path) ||
		!FSLHouseLayout::FindShortestDoorwayPath(HouseSpec, Plan.Act1ClueRoom, TEXT("FloodedBasement"), Path) ||
		!FSLHouseLayout::FindShortestDoorwayPath(HouseSpec, TEXT("FloodedBasement"), Plan.Act2ClueRoom, Path) ||
		!FSLHouseLayout::FindShortestDoorwayPath(HouseSpec, Plan.Act2ClueRoom, Plan.SecretTapeRoom, Path) ||
		!FSLHouseLayout::FindShortestDoorwayPath(HouseSpec, Plan.SecretTapeRoom, TEXT("FloodedBasement"), Path))
	{
		OutError = FString::Printf(TEXT("Seed %d produced unreachable clue chain!"), Plan.Seed);
		return false;
	}
	if (Plan.BreakerCode.Len() < 5)
	{
		OutError = TEXT("BreakerCode empty or malformed");
		return false;
	}
	OutError.Reset();
	return true;
}

bool USLInvestigationDirector::VerifySeedsDiverge(const FSLRunSeedPlan& PlanA, const FSLRunSeedPlan& PlanB, FString& OutError)
{
	if (PlanA.EqualsPlan(PlanB))
	{
		OutError = FString::Printf(TEXT("KNOWN-BAD-RED: Distinct seeds %d and %d produced identical clue plans!"), PlanA.Seed, PlanB.Seed);
		return false;
	}
	OutError.Reset();
	return true;
}

void USLInvestigationDirector::ApplySeedPlanToWorld()
{
	UWorld* W = GetWorld();
	if (!W) return;

	for (TActorIterator<ASLEvidenceActor> It(W); It; ++It)
	{
		ASLEvidenceActor* Ev = *It;
		if (!Ev) continue;

		if (Ev->bIsSecretClue || Ev->EvidenceId.Contains(TEXT("Secret")))
		{
			Ev->SetActorLocation(GetRoomClueAnchor(SeedPlan.SecretTapeRoom, true));
		}
		else if (Ev->MinRequiredAct == 1 || Ev->EvidenceId.Contains(TEXT("Act1")))
		{
			Ev->SetActorLocation(GetRoomClueAnchor(SeedPlan.Act1ClueRoom, false));
		}
		else if (Ev->MinRequiredAct == 2 || Ev->EvidenceId.Contains(TEXT("Act2")))
		{
			Ev->SetActorLocation(GetRoomClueAnchor(SeedPlan.Act2ClueRoom, false));
		}
		else if (Ev->MinRequiredAct == 3 || Ev->EvidenceId.Contains(TEXT("Act3")))
		{
			Ev->SetActorLocation(GetRoomClueAnchor(SeedPlan.Act3ClueRoom, false));
		}
	}

	TArray<ASLAnomalyProp*> Portraits;
	for (TActorIterator<ASLAnomalyProp> It(W); It; ++It)
	{
		if (ASLAnomalyProp* Prop = *It)
		{
			if (Prop->AnomalyKind == ESLAnomalyKind::PortraitSwap)
			{
				Portraits.Add(Prop);
			}
		}
	}
	Portraits.Sort([](const ASLAnomalyProp& A, const ASLAnomalyProp& B) {
		return A.AnomalyId < B.AnomalyId;
	});
	if (Portraits.Num() > 0)
	{
		const int32 HauntedIdx = FMath::Abs(SeedPlan.HauntedPortraitVariant) % Portraits.Num();
		for (int32 i = 0; i < Portraits.Num(); ++i)
		{
			Portraits[i]->DirectorPriority = (i == HauntedIdx) ? 25 : i;
			Portraits[i]->ShiftedRelativeRot.Roll = (i == HauntedIdx) ? 14.0f : 6.0f;
		}
	}

	const FVector AmbushLoc = GetRoomAmbushSpawn(SeedPlan.PrimaryAmbushRoom);
	for (TActorIterator<ASLMimicStalker> It(W); It; ++It)
	{
		if (ASLMimicStalker* Stalker = *It)
		{
			Stalker->ResetStalker(AmbushLoc, FRotator(0.0f, -90.0f, 0.0f));
		}
	}
}

void USLInvestigationDirector::ResetCampaign(int32 InSeed)
{
	SeedPlan = GenerateSeedPlan(InSeed);
	CurrentAct = 1;
	CollectedEvidenceIds.Reset();
	SecretCluesFound = 0;
	bLockdownDisarmed = false;
	ActiveEnding = ESLGameEnding::None;
	ActiveNoteTitle.Reset();
	ActiveNoteBody.Reset();
	NoteDisplayTimerSec = 0.0f;

	if (UWorld* W = GetWorld())
	{
		if (USLPerceptionDirector* Perc = W->GetSubsystem<USLPerceptionDirector>())
		{
			Perc->SetActLevel(1);
		}
		ApplySeedPlanToWorld();
		SyncDoorStatesInWorld();
	}
}

void USLInvestigationDirector::RestoreFromSaveState(const FSLSaveState& Save)
{
	SeedPlan = GenerateSeedPlan(Save.RunSeed);
	CurrentAct = FMath::Clamp(Save.CurrentAct, 1, 4);
	CollectedEvidenceIds = Save.CollectedEvidenceIds;
	SecretCluesFound = FMath::Max(0, Save.SecretCluesFound);
	bLockdownDisarmed = Save.bLockdownDisarmed || (CurrentAct >= 4);
	ActiveEnding = ESLGameEnding::None;
	ActiveNoteTitle.Reset();
	ActiveNoteBody.Reset();
	NoteDisplayTimerSec = 0.0f;

	if (UWorld* W = GetWorld())
	{
		ApplySeedPlanToWorld();
		for (TActorIterator<ASLEvidenceActor> It(W); It; ++It)
		{
			if (ASLEvidenceActor* Ev = *It)
			{
				Ev->bCollected = CollectedEvidenceIds.Contains(Ev->EvidenceId);
			}
		}
		if (USLPerceptionDirector* Perc = W->GetSubsystem<USLPerceptionDirector>())
		{
			Perc->SetActLevel(CurrentAct);
		}
		SyncDoorStatesInWorld();
	}

	UE_LOG(LogSecondLook, Log, TEXT("SL_CAMPAIGN: Restored saved run cleanly (Seed=%d Act=%d Collected=%d Secret=%d)"),
		SeedPlan.Seed, CurrentAct, CollectedEvidenceIds.Num(), SecretCluesFound);
}

void USLInvestigationDirector::SyncDoorStatesInWorld()
{
	UWorld* W = GetWorld();
	if (!W) return;

	for (TActorIterator<ASLDoorActor> It(W); It; ++It)
	{
		ASLDoorActor* Door = *It;
		if (!Door) continue;
		if (Door->DoorId == TEXT("Front_FalseExit"))
		{
			// Deceptive bait: unlocks during Act 4 Lockdown while True Exit waits in Basement
			Door->bLocked = (CurrentAct < 4);
		}
		else if (Door->DoorId == TEXT("Door_True_BasementExit") || Door->DoorId == TEXT("True_BasementExit"))
		{
			Door->bLocked = !(CurrentAct >= 4 && bLockdownDisarmed);
		}
	}
}

bool USLInvestigationDirector::CollectEvidence(
	const FString& EvidenceId,
	int32 MinRequiredAct,
	int32 UnlocksAct,
	bool bIsSecretTape,
	bool bRequiresSensorInspection,
	bool bPlayerInspectedWithCamOrDvr,
	const FString& NoteTitle,
	const FString& NoteBody,
	FString& OutFeedback)
{
	if (ActiveEnding != ESLGameEnding::None)
	{
		OutFeedback = TEXT("Investigation already concluded.");
		return false;
	}
	if (CurrentAct < MinRequiredAct)
	{
		OutFeedback = FString::Printf(TEXT("LOCKED UNTIL ACT %d"), MinRequiredAct);
		ActiveNoteTitle = TEXT("ACCESS RESTRICTED");
		ActiveNoteBody = FString::Printf(TEXT("Investigate Act %d leads first (check %s)."), CurrentAct,
			CurrentAct == 1 ? *SeedPlan.Act1ClueRoom : *SeedPlan.Act2ClueRoom);
		NoteDisplayTimerSec = 4.5f;
		return false;
	}
	if (bRequiresSensorInspection && !bPlayerInspectedWithCamOrDvr)
	{
		OutFeedback = TEXT("USE EVIDENCE CAM [RMB] OR DVR [R] FIRST");
		ActiveNoteTitle = TEXT("SENSOR VERIFICATION REQUIRED");
		ActiveNoteBody = TEXT("Nothing reads clearly under naked lighting. Raise Evidence Cam [RMB] or scrub [R] tape.");
		NoteDisplayTimerSec = 5.0f;
		return false;
	}

	const bool bFirstPickup = !CollectedEvidenceIds.Contains(EvidenceId);
	if (bFirstPickup)
	{
		CollectedEvidenceIds.Add(EvidenceId);
		if (bIsSecretTape)
		{
			++SecretCluesFound;
		}
	}

	if (UnlocksAct > CurrentAct)
	{
		CurrentAct = FMath::Clamp(UnlocksAct, 1, 4);
		if (UWorld* W = GetWorld())
		{
			if (USLPerceptionDirector* Perc = W->GetSubsystem<USLPerceptionDirector>())
			{
				Perc->SetActLevel(CurrentAct);
			}
		}
	}

	if (CurrentAct >= 4 && !bIsSecretTape && EvidenceId.Contains(TEXT("Cipher")))
	{
		bLockdownDisarmed = true;
	}
	else if (CurrentAct >= 4 && bFirstPickup && UnlocksAct >= 4)
	{
		bLockdownDisarmed = true;
	}

	if (UWorld* W = GetWorld())
	{
		if (ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(W)))
		{
			GM->SaveState.RunSeed = SeedPlan.Seed;
			GM->SaveState.CurrentAct = CurrentAct;
			GM->SaveState.EvidenceKeysFound = CollectedEvidenceIds.Num();
			GM->SaveState.SecretCluesFound = SecretCluesFound;
			GM->SaveState.CollectedEvidenceIds = CollectedEvidenceIds;
			GM->SaveState.bLockdownDisarmed = bLockdownDisarmed;
			GM->SaveState.bResumeSavedRun = true;
			GM->SaveCurrentState();
		}
	}

	SyncDoorStatesInWorld();

	// Inject dynamic Seed Breaker Code & dynamic room names directly into notes
	FString FormattedBody = NoteBody;
	FormattedBody.ReplaceInline(TEXT("{CODE}"), *SeedPlan.BreakerCode);
	FormattedBody.ReplaceInline(TEXT("{ACT1}"), *SeedPlan.Act1ClueRoom);
	FormattedBody.ReplaceInline(TEXT("{ACT2}"), *SeedPlan.Act2ClueRoom);
	FormattedBody.ReplaceInline(TEXT("{SECRET}"), *SeedPlan.SecretTapeRoom);

	ActiveNoteTitle = NoteTitle;
	ActiveNoteBody = FormattedBody;
	NoteDisplayTimerSec = 7.5f;
	OutFeedback = FString::Printf(TEXT("COLLECTED: %s"), *NoteTitle);

	UE_LOG(LogSecondLook, Log, TEXT("SL_CAMPAIGN: Collected '%s' (Act=%d Secret=%d Disarmed=%d)"),
		*EvidenceId, CurrentAct, SecretCluesFound, bLockdownDisarmed ? 1 : 0);
	return true;
}

ESLGameEnding USLInvestigationDirector::TryAttemptExit(const FString& DoorId, FString& OutMessage)
{
	if (DoorId == TEXT("Front_FalseExit"))
	{
		if (CurrentAct < 4)
		{
			OutMessage = TEXT("DEADBOLT SEALED FROM OUTSIDE.");
			return ESLGameEnding::None;
		}
		ActiveEnding = ESLGameEnding::Deceived_Loop;
		OutMessage = TEXT("DECEIVED: Front doorway loops back into mimic territory.");
		if (UWorld* W = GetWorld())
		{
			if (ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(W)))
			{
				GM->SaveState.LastEnding = ActiveEnding;
				++GM->SaveState.RunsCompleted;
				GM->SaveState.CurrentAct = 1;
				GM->SaveState.EvidenceKeysFound = 0;
				GM->SaveState.SecretCluesFound = 0;
				GM->SaveState.CollectedEvidenceIds.Reset();
				GM->SaveState.bLockdownDisarmed = false;
				GM->SaveState.bResumeSavedRun = false;
				GM->SaveCurrentState();
				GM->SetPauseMenuOpen(false);
				if (APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0))
				{
					PC->bShowMouseCursor = true;
					PC->SetInputMode(FInputModeGameAndUI());
				}
			}
		}
		return ActiveEnding;
	}

	if (DoorId == TEXT("Door_True_BasementExit") || DoorId == TEXT("True_BasementExit"))
	{
		if (CurrentAct < 4 || !bLockdownDisarmed)
		{
			OutMessage = FString::Printf(TEXT("BULKHEAD LOCKED // ACT %d OF 4 IN PROGRESS."), CurrentAct);
			return ESLGameEnding::None;
		}
		ActiveEnding = (SecretCluesFound >= 1) ? ESLGameEnding::UncannyDoubt_Secret : ESLGameEnding::Truth_Escaped;
		OutMessage = (ActiveEnding == ESLGameEnding::UncannyDoubt_Secret)
			? TEXT("SECRET ARCHIVE RECOVERED: Uncanny footage exposed.")
			: TEXT("TRUTH ESCAPED: Breached true basement bulkhead safely.");
		if (UWorld* W = GetWorld())
		{
			if (ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(W)))
			{
				GM->SaveState.LastEnding = ActiveEnding;
				++GM->SaveState.RunsCompleted;
				GM->SaveState.CurrentAct = 1;
				GM->SaveState.EvidenceKeysFound = 0;
				GM->SaveState.SecretCluesFound = 0;
				GM->SaveState.CollectedEvidenceIds.Reset();
				GM->SaveState.bLockdownDisarmed = false;
				GM->SaveState.bResumeSavedRun = false;
				GM->SaveCurrentState();
				GM->SetPauseMenuOpen(false);
				if (APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0))
				{
					PC->bShowMouseCursor = true;
					PC->SetInputMode(FInputModeGameAndUI());
				}
			}
		}
		return ActiveEnding;
	}

	return ESLGameEnding::None;
}

void USLInvestigationDirector::TriggerStalkerCatch()
{
	if (ActiveEnding != ESLGameEnding::None) return;
	ActiveEnding = ESLGameEnding::Assimilated_Caught;
	if (UWorld* W = GetWorld())
	{
		if (ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(W)))
		{
			GM->SaveState.LastEnding = ActiveEnding;
			GM->SaveState.bResumeSavedRun = false;
			GM->SaveCurrentState();
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(W, 0))
			{
				PC->bShowMouseCursor = true;
				PC->SetInputMode(FInputModeGameAndUI());
			}
		}
	}
}

FString USLInvestigationDirector::GetCurrentObjectiveHint() const
{
	switch (CurrentAct)
	{
	case 1:  return FString::Printf(TEXT("ACT I // ARRIVAL — RECOVER FUSE RELAY (CLUE: %s)"), *SeedPlan.Act1ClueRoom.ToUpper());
	case 2:  return FString::Printf(TEXT("ACT II // ARCHIVE — INSPECT LEDGER & MIRROR (%s)"), *SeedPlan.Act2ClueRoom.ToUpper());
	case 3:  return FString::Printf(TEXT("ACT III // TAPE CIPHER — VERIFY [R] DVR FOOTAGE (%s)"), *SeedPlan.BreakerCode);
	default: return bLockdownDisarmed
		? TEXT("ACT IV // LOCKDOWN — FIND THE REAL EXIT (DO NOT TRUST THE FRONT DOOR)")
		: TEXT("ACT IV // LOCKDOWN — VERIFY FINAL CIPHER IN BASEMENT");
	}
}

void USLInvestigationDirector::DismissActiveNote()
{
	NoteDisplayTimerSec = 0.0f;
	ActiveNoteTitle.Reset();
	ActiveNoteBody.Reset();
}

void USLInvestigationDirector::TickNoteTimer(float DeltaTime)
{
	if (NoteDisplayTimerSec > 0.0f)
	{
		NoteDisplayTimerSec = FMath::Max(0.0f, NoteDisplayTimerSec - DeltaTime);
		if (NoteDisplayTimerSec <= 0.0f)
		{
			DismissActiveNote();
		}
	}
}
