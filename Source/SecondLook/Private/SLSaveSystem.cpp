#include "SLSaveSystem.h"

#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

FString FSLSaveSystem::GetDefaultSavePath()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), TEXT("SecondLook_Slot0.json"));
}

FString FSLSaveSystem::SerializeToJson(const FSLSaveState& Data)
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("version"), CurrentSchemaVersion);
	Root->SetNumberField(TEXT("run_seed"), Data.RunSeed);
	Root->SetNumberField(TEXT("current_act"), Data.CurrentAct);
	Root->SetNumberField(TEXT("evidence_keys"), Data.EvidenceKeysFound);
	Root->SetNumberField(TEXT("secret_clues"), Data.SecretCluesFound);
	Root->SetNumberField(TEXT("runs_completed"), Data.RunsCompleted);
	Root->SetNumberField(TEXT("last_ending"), static_cast<int32>(Data.LastEnding));
	Root->SetBoolField(TEXT("lockdown_disarmed"), Data.bLockdownDisarmed);
	Root->SetBoolField(TEXT("resume_saved_run"), Data.bResumeSavedRun);

	TArray<TSharedPtr<FJsonValue>> CollectedArr;
	for (const FString& Id : Data.CollectedEvidenceIds)
	{
		CollectedArr.Add(MakeShared<FJsonValueString>(Id));
	}
	Root->SetArrayField(TEXT("collected_ids"), CollectedArr);

	TSharedRef<FJsonObject> Habit = MakeShared<FJsonObject>();
	Habit->SetNumberField(TEXT("closet_hides"), Data.HabitProfile.ClosetHideCount);
	Habit->SetNumberField(TEXT("darkness_wait_sec"), Data.HabitProfile.DarknessWaitSec);
	Habit->SetNumberField(TEXT("backtracks"), Data.HabitProfile.BacktrackCount);
	Habit->SetNumberField(TEXT("playback_scrubs"), Data.HabitProfile.PlaybackScrubCount);
	Root->SetObjectField(TEXT("habit"), Habit);

	TSharedRef<FJsonObject> Settings = MakeShared<FJsonObject>();
	Settings->SetBoolField(TEXT("reduce_head_bob"), Data.Settings.bReduceHeadBob);
	Settings->SetBoolField(TEXT("invert_look_y"), Data.Settings.bInvertLookY);
	Settings->SetNumberField(TEXT("mouse_sens"), Data.Settings.MouseSensitivity);
	Settings->SetNumberField(TEXT("gamma_offset"), Data.Settings.GammaOffset);
	Root->SetObjectField(TEXT("settings"), Settings);

	FString Output;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Root, Writer);
	return Output;
}

bool FSLSaveSystem::DeserializeFromJson(const FString& JsonStr, FSLSaveState& OutData)
{
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}

	int32 Version = 0;
	if (!Root->TryGetNumberField(TEXT("version"), Version) || Version <= 0 || Version > CurrentSchemaVersion)
	{
		return false;
	}

	OutData.SaveVersion = Version;
	Root->TryGetNumberField(TEXT("run_seed"), OutData.RunSeed);
	Root->TryGetNumberField(TEXT("current_act"), OutData.CurrentAct);
	Root->TryGetNumberField(TEXT("evidence_keys"), OutData.EvidenceKeysFound);
	Root->TryGetNumberField(TEXT("secret_clues"), OutData.SecretCluesFound);
	Root->TryGetNumberField(TEXT("runs_completed"), OutData.RunsCompleted);
	int32 EndingInt = 0;
	if (Root->TryGetNumberField(TEXT("last_ending"), EndingInt))
	{
		OutData.LastEnding = static_cast<ESLGameEnding>(FMath::Clamp(EndingInt, 0, static_cast<int32>(ESLGameEnding::Assimilated_Caught)));
	}
	Root->TryGetBoolField(TEXT("lockdown_disarmed"), OutData.bLockdownDisarmed);
	Root->TryGetBoolField(TEXT("resume_saved_run"), OutData.bResumeSavedRun);
	OutData.CollectedEvidenceIds.Reset();
	const TArray<TSharedPtr<FJsonValue>>* CollectedArr = nullptr;
	if (Root->TryGetArrayField(TEXT("collected_ids"), CollectedArr) && CollectedArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *CollectedArr)
		{
			FString IdStr;
			if (Val.IsValid() && Val->TryGetString(IdStr) && !IdStr.IsEmpty())
			{
				OutData.CollectedEvidenceIds.AddUnique(IdStr);
			}
		}
	}
	OutData.CurrentAct = FMath::Clamp(OutData.CurrentAct, 1, 4);
	OutData.EvidenceKeysFound = FMath::Max(0, OutData.EvidenceKeysFound);
	OutData.SecretCluesFound = FMath::Max(0, OutData.SecretCluesFound);
	OutData.RunsCompleted = FMath::Max(0, OutData.RunsCompleted);

	const TSharedPtr<FJsonObject>* HabitObj = nullptr;
	if (Root->TryGetObjectField(TEXT("habit"), HabitObj) && HabitObj && HabitObj->IsValid())
	{
		(*HabitObj)->TryGetNumberField(TEXT("closet_hides"), OutData.HabitProfile.ClosetHideCount);
		double DarkSec = 0.0;
		if ((*HabitObj)->TryGetNumberField(TEXT("darkness_wait_sec"), DarkSec))
		{
			OutData.HabitProfile.DarknessWaitSec = FMath::Max(0.0f, static_cast<float>(DarkSec));
		}
		(*HabitObj)->TryGetNumberField(TEXT("backtracks"), OutData.HabitProfile.BacktrackCount);
		(*HabitObj)->TryGetNumberField(TEXT("playback_scrubs"), OutData.HabitProfile.PlaybackScrubCount);
		OutData.HabitProfile.ClosetHideCount = FMath::Max(0, OutData.HabitProfile.ClosetHideCount);
		OutData.HabitProfile.BacktrackCount = FMath::Max(0, OutData.HabitProfile.BacktrackCount);
		OutData.HabitProfile.PlaybackScrubCount = FMath::Max(0, OutData.HabitProfile.PlaybackScrubCount);
	}

	const TSharedPtr<FJsonObject>* SettingsObj = nullptr;
	if (Root->TryGetObjectField(TEXT("settings"), SettingsObj) && SettingsObj && SettingsObj->IsValid())
	{
		(*SettingsObj)->TryGetBoolField(TEXT("reduce_head_bob"), OutData.Settings.bReduceHeadBob);
		(*SettingsObj)->TryGetBoolField(TEXT("invert_look_y"), OutData.Settings.bInvertLookY);
		double Sens = 0.70;
		if ((*SettingsObj)->TryGetNumberField(TEXT("mouse_sens"), Sens))
		{
			OutData.Settings.MouseSensitivity = FMath::Clamp(static_cast<float>(Sens), 0.15f, 2.5f);
		}
		double Gamma = 0.0;
		if ((*SettingsObj)->TryGetNumberField(TEXT("gamma_offset"), Gamma))
		{
			OutData.Settings.GammaOffset = FMath::Clamp(static_cast<float>(Gamma), -1.0f, 1.0f);
		}
	}

	return true;
}

bool FSLSaveSystem::SaveAtomic(const FSLSaveState& Data, const FString& CustomPath)
{
	const FString TargetPath = CustomPath.IsEmpty() ? GetDefaultSavePath() : CustomPath;
	const FString Dir = FPaths::GetPath(TargetPath);
	IFileManager::Get().MakeDirectory(*Dir, true);

	const FString TmpPath = TargetPath + TEXT(".tmp");
	const FString BakPath = TargetPath + TEXT(".bak");
	const FString Payload = SerializeToJson(Data);

	if (!FFileHelper::SaveStringToFile(Payload, *TmpPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		return false;
	}
	if (IFileManager::Get().FileExists(*TargetPath))
	{
		IFileManager::Get().Move(*BakPath, *TargetPath, true, true);
	}
	return IFileManager::Get().Move(*TargetPath, *TmpPath, true, true);
}

bool FSLSaveSystem::LoadDefensive(FSLSaveState& OutData, const FString& CustomPath)
{
	const FString TargetPath = CustomPath.IsEmpty() ? GetDefaultSavePath() : CustomPath;
	const FString BakPath = TargetPath + TEXT(".bak");

	auto TryRead = [&](const FString& Path) -> bool
	{
		FString Raw;
		if (FFileHelper::LoadFileToString(Raw, *Path))
		{
			return DeserializeFromJson(Raw, OutData);
		}
		return false;
	};

	if (IFileManager::Get().FileExists(*TargetPath) && TryRead(TargetPath))
	{
		return true;
	}
	if (IFileManager::Get().FileExists(*BakPath) && TryRead(BakPath))
	{
		return true;
	}
	return false;
}
