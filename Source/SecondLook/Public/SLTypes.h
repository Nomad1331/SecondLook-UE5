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
	FSLHabitProfile HabitProfile;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|Save")
	FSLPlayerSettings Settings;
};
