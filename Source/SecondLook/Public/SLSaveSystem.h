#pragma once

#include "CoreMinimal.h"
#include "SLTypes.h"

/**
 * Atomic JSON save/load helper for Second Look progression, settings & habit telemetry.
 * Writes temp -> swaps .bak -> renames target; rejects corrupt JSON and future schemas.
 */
class SECONDLOOK_API FSLSaveSystem
{
public:
	static constexpr int32 CurrentSchemaVersion = 1;

	static FString GetDefaultSavePath();
	static FString SerializeToJson(const FSLSaveState& Data);
	static bool DeserializeFromJson(const FString& JsonStr, FSLSaveState& OutData);
	static bool SaveAtomic(const FSLSaveState& Data, const FString& CustomPath = TEXT(""));
	static bool LoadDefensive(FSLSaveState& OutData, const FString& CustomPath = TEXT(""));
};
