#pragma once

#include "CoreMinimal.h"
#include "SLTypes.generated.h"

UENUM(BlueprintType)
enum class ESLObserveState : uint8
{
	DirectObserve   UMETA(DisplayName = "Direct Observe (Locked)"),
	PeripheralGuard UMETA(DisplayName = "Peripheral Guard (Locked)"),
	UnobservedShift UMETA(DisplayName = "Unobserved (Shift Eligible)")
};

UENUM(BlueprintType)
enum class ESLGameEnding : uint8
{
	None                 UMETA(DisplayName = "In Progress"),
	Truth_Escaped        UMETA(DisplayName = "Truth Escaped (True Basement Exit)"),
	Deceived_Loop        UMETA(DisplayName = "Deceived Loop (False Front Door Trap)"),
	UncannyDoubt_Secret  UMETA(DisplayName = "Uncanny Doubt (Classified Archive Ending)"),
	Assimilated_Caught   UMETA(DisplayName = "Signal Lost (Assimilated)")
};

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLRunSeedPlan
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Seed")
	int32 Seed = 1049;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Seed")
	FString BreakerCode = TEXT("417");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Seed")
	FString Act1ClueRoom = TEXT("LivingRoom");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Seed")
	FString Act2ClueRoom = TEXT("Study");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Seed")
	FString Act3ClueRoom = TEXT("FloodedBasement");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Seed")
	FString SecretTapeRoom = TEXT("Closet");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Seed")
	FString PrimaryAmbushRoom = TEXT("HallwayB");

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Seed")
	int32 HauntedPortraitVariant = 0;

	bool EqualsPlan(const FSLRunSeedPlan& Other) const
	{
		return BreakerCode == Other.BreakerCode &&
			Act1ClueRoom == Other.Act1ClueRoom &&
			Act2ClueRoom == Other.Act2ClueRoom &&
			SecretTapeRoom == Other.SecretTapeRoom &&
			PrimaryAmbushRoom == Other.PrimaryAmbushRoom &&
			HauntedPortraitVariant == Other.HauntedPortraitVariant;
	}
};

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLHabitProfile
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Telemetry")
	int32 ClosetHideCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Telemetry")
	float DarknessWaitSec = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Telemetry")
	int32 BacktrackCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Telemetry")
	int32 PlaybackScrubCount = 0;
};

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLPlayerSettings
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Settings")
	bool bReduceHeadBob = false;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Settings")
	bool bInvertLookY = false;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Settings")
	float MouseSensitivity = 0.70f;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Settings")
	float GammaOffset = 0.0f;
};

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLSaveState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	int32 SaveVersion = 1;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	int32 RunSeed = 1049;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	int32 CurrentAct = 1;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	int32 EvidenceKeysFound = 0;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	int32 SecretCluesFound = 0;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	int32 RunsCompleted = 0;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	ESLGameEnding LastEnding = ESLGameEnding::None;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	TArray<FString> CollectedEvidenceIds;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	bool bLockdownDisarmed = false;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	bool bResumeSavedRun = false;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	FSLHabitProfile HabitProfile;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	FSLPlayerSettings Settings;
};
