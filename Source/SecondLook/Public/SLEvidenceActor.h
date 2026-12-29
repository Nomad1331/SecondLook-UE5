#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLEvidenceActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class ASLPlayerCharacter;

UENUM(BlueprintType)
enum class ESLEvidenceKind : uint8
{
	CaseNote        UMETA(DisplayName = "Analog Case Note"),
	BreakerSwitch   UMETA(DisplayName = "Basement Breaker Panel"),
	ArchiveLedger   UMETA(DisplayName = "Family Archive Ledger"),
	DvrCipherClue   UMETA(DisplayName = "Playback-Verified Cipher"),
	SecretReelTape  UMETA(DisplayName = "Hidden Archive Tape")
};

/**
 * Grounded physical evidence clue or switch advancing Acts 1-4 without floating UI waypoints.
 */
UCLASS()
class SECONDLOOK_API ASLEvidenceActor : public AActor
{
	GENERATED_BODY()

public:
	ASLEvidenceActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Evidence")
	TObjectPtr<USceneComponent> EvidenceRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Evidence")
	TObjectPtr<UStaticMeshComponent> EvidenceMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Evidence")
	FString EvidenceId = TEXT("Note_01");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Evidence")
	ESLEvidenceKind EvidenceKind = ESLEvidenceKind::CaseNote;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Evidence")
	int32 MinRequiredAct = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Evidence")
	int32 UnlocksAct = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Evidence")
	bool bIsSecretClue = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Evidence")
	bool bRequiresSensorInspection = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Evidence")
	FString PromptTitle = TEXT("INSPECT CASE DOSSIER");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Evidence")
	FString NoteBody = TEXT("Breaker auxiliary switch isolated to basement shaft.");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Evidence")
	bool bCollected = false;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Evidence")
	bool InteractCollect(const ASLPlayerCharacter* Player, FString& OutFeedback);

	UFUNCTION(BlueprintPure, Category = "SecondLook|Evidence")
	FString GetInteractPrompt() const;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Evidence")
	void ResetEvidence();
};
