#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SLTypes.h"
#include "SLInvestigationDirector.generated.h"

class ASLPlayerCharacter;

/**
 * Manages the 4-Act investigation puzzle graph, deterministic seeded clue/portrait/ambush
 * placement across L_SuburbanHouse, save/resume state restoration, True vs False Exits, and 4 endings.
 */
UCLASS()
class SECONDLOOK_API USLInvestigationDirector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	int32 CurrentAct = 1;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	FSLRunSeedPlan SeedPlan;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	TArray<FString> CollectedEvidenceIds;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	int32 SecretCluesFound = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	bool bLockdownDisarmed = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	ESLGameEnding ActiveEnding = ESLGameEnding::None;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	FString ActiveNoteTitle;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	FString ActiveNoteBody;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Campaign")
	float NoteDisplayTimerSec = 0.0f;

	UFUNCTION(BlueprintPure, Category = "SecondLook|Seed")
	static FSLRunSeedPlan GenerateSeedPlan(int32 InSeed);

	UFUNCTION(BlueprintPure, Category = "SecondLook|Seed")
	static FVector GetRoomClueAnchor(const FString& RoomId, bool bIsSecretOffset = false);

	UFUNCTION(BlueprintPure, Category = "SecondLook|Seed")
	static FVector GetRoomAmbushSpawn(const FString& RoomId);

	UFUNCTION(BlueprintPure, Category = "SecondLook|Seed")
	static bool VerifySeedSolvability(const FSLRunSeedPlan& Plan, FString& OutError);

	UFUNCTION(BlueprintPure, Category = "SecondLook|Seed")
	static bool VerifySeedsDiverge(const FSLRunSeedPlan& PlanA, const FSLRunSeedPlan& PlanB, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Campaign")
	void ResetCampaign(int32 InSeed = 1049);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Campaign")
	void RestoreFromSaveState(const FSLSaveState& Save);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Campaign")
	void ApplySeedPlanToWorld();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Campaign")
	bool CollectEvidence(
		const FString& EvidenceId,
		int32 MinRequiredAct,
		int32 UnlocksAct,
		bool bIsSecretTape,
		bool bRequiresSensorInspection,
		bool bPlayerInspectedWithCamOrDvr,
		const FString& NoteTitle,
		const FString& NoteBody,
		FString& OutFeedback);

	/** Evaluates DoorId escape attempt: Front_FalseExit always springs Mimic trap; True_BasementExit requires Act 4. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|Campaign")
	ESLGameEnding TryAttemptExit(const FString& DoorId, FString& OutMessage);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Campaign")
	void TriggerStalkerCatch();

	UFUNCTION(BlueprintPure, Category = "SecondLook|Campaign")
	FString GetCurrentObjectiveHint() const;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Campaign")
	void DismissActiveNote();

	void TickNoteTimer(float DeltaTime);
	void SyncDoorStatesInWorld();
};
