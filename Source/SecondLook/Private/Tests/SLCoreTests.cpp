#include "Misc/AutomationTest.h"
#include "SLPlayerCharacter.h"
#include "SLSaveSystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLCoreAtomicSaveTest,
	"SecondLook.Core.AtomicSaveAndSchema",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLCoreAtomicSaveTest::RunTest(const FString& Parameters)
{
	const FString TestPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), TEXT("SL_TestSlot.json"));
	IFileManager::Get().Delete(*TestPath);
	IFileManager::Get().Delete(*(TestPath + TEXT(".bak")));

	FSLSaveState First;
	First.RunSeed = 4242;
	First.CurrentAct = 2;
	First.EvidenceKeysFound = 3;
	First.HabitProfile.ClosetHideCount = 4;
	First.HabitProfile.DarknessWaitSec = 18.5f;
	First.HabitProfile.PlaybackScrubCount = 7;
	First.Settings.bReduceHeadBob = true;
	First.Settings.MouseSensitivity = 0.90f;

	TestTrue(TEXT("SaveAtomic writes primary save cleanly"), FSLSaveSystem::SaveAtomic(First, TestPath));

	FSLSaveState Second = First;
	Second.CurrentAct = 3;
	TestTrue(TEXT("Second SaveAtomic creates .bak backup"), FSLSaveSystem::SaveAtomic(Second, TestPath));

	// Simulate mid-write crash/corruption on primary -> must fall back cleanly to First (.bak)!
	FFileHelper::SaveStringToFile(TEXT("{BROKEN_JSON"), *TestPath);
	FSLSaveState Recovered;
	TestTrue(TEXT("LoadDefensive recovers from .bak on primary corruption"), FSLSaveSystem::LoadDefensive(Recovered, TestPath));
	TestEqual(TEXT("Recovered backup RunSeed matches 4242"), Recovered.RunSeed, 4242);
	TestEqual(TEXT("Recovered backup CurrentAct matches 2"), Recovered.CurrentAct, 2);
	TestEqual(TEXT("Recovered backup ClosetHideCount matches 4"), Recovered.HabitProfile.ClosetHideCount, 4);
	TestTrue(TEXT("Recovered backup bReduceHeadBob matches true"), Recovered.Settings.bReduceHeadBob);

	FSLSaveState BadFuture;
	TestFalse(TEXT("KNOWN-BAD-RED guard: future SaveVersion 999 must be rejected"),
		FSLSaveSystem::DeserializeFromJson(TEXT("{\"version\":999,\"run_seed\":100}"), BadFuture));
	TestFalse(TEXT("KNOWN-BAD-RED guard: version 0 or negative must be rejected"),
		FSLSaveSystem::DeserializeFromJson(TEXT("{\"version\":0,\"run_seed\":100}"), BadFuture));

	IFileManager::Get().Delete(*TestPath);
	IFileManager::Get().Delete(*(TestPath + TEXT(".bak")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLCorePlayerBoundsTest,
	"SecondLook.Core.PlayerAndInputBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLCorePlayerBoundsTest::RunTest(const FString& Parameters)
{
	const ASLPlayerCharacter* CDO = GetDefault<ASLPlayerCharacter>();
	TestNotNull(TEXT("Player CDO valid"), CDO);
	if (!CDO) return false;

	TestNotNull(TEXT("EyeCamera exists on CDO"), CDO->EyeCamera.Get());
	TestNotNull(TEXT("Flashlight exists on CDO"), CDO->Flashlight.Get());
	TestEqual(TEXT("Player capsule radius matches doorway clearance spec (30cm)"),
		CDO->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), 30.0f);
	if (CDO->Flashlight)
	{
		TestTrue(TEXT("Single primary flashlight casts shadows cleanly"), CDO->Flashlight->CastShadows != 0);
	}
	return true;
}

#endif
