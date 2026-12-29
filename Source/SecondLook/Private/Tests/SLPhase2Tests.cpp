#include "Misc/AutomationTest.h"
#include "SLAudioEngine.h"
#include "SLBodycamCameraComponent.h"
#include "SLDoorActor.h"
#include "SLGameMode.h"
#include "SLHUD.h"
#include "SLPlayerCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPhase2BodycamSpringTest,
	"SecondLook.Camera.BodycamSpringAndHeadBob",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPhase2BodycamSpringTest::RunTest(const FString& Parameters)
{
	// Verify framerate-independent convergence across 30 FPS vs 144 FPS
	FSLSpringDamperState S30;
	FString Err;
	TestTrue(TEXT("Impulse at 30Hz step valid"),
		USLBodycamCameraComponent::StepLookSpring(S30, 1.0f / 30.0f, FVector2D(12.0f, 0.0f), 140.0f, 18.0f, Err));
	for (int32 i = 0; i < 60; ++i)
	{
		USLBodycamCameraComponent::StepLookSpring(S30, 1.0f / 30.0f, FVector2D::ZeroVector, 140.0f, 18.0f, Err);
	}
	TestTrue(TEXT("30Hz spring settles cleanly < 0.05 after 2s"), S30.Value.Size() < 0.05f);

	FSLSpringDamperState S144;
	USLBodycamCameraComponent::StepLookSpring(S144, 1.0f / 144.0f, FVector2D(12.0f, 0.0f), 140.0f, 18.0f, Err);
	for (int32 i = 0; i < 288; ++i)
	{
		USLBodycamCameraComponent::StepLookSpring(S144, 1.0f / 144.0f, FVector2D::ZeroVector, 140.0f, 18.0f, Err);
	}
	TestTrue(TEXT("144Hz spring settles cleanly < 0.05 after 2s"), S144.Value.Size() < 0.05f);

	// Accessibility: bReduceHeadBob MUST zero all breath/gait oscillation
	FVector2D BobCm = FVector2D(5.0f, 5.0f);
	float RollDeg = 3.0f;
	USLBodycamCameraComponent::ComputeGaitAndBreathBob(1.5f, 380.0f, false, true, true, BobCm, RollDeg);
	TestEqual(TEXT("bReduceHeadBob zeros X/Z bob"), BobCm, FVector2D::ZeroVector);
	TestEqual(TEXT("bReduceHeadBob zeros roll"), RollDeg, 0.0f);

	// KNOWN-BAD-RED: Undamped / negative damping MUST be rejected cleanly
	FSLSpringDamperState BadState;
	FString BadErr;
	TestFalse(TEXT("KNOWN-BAD-RED: Damping <= 0 fails stability check"),
		USLBodycamCameraComponent::StepLookSpring(BadState, 1.0f / 60.0f, FVector2D(5.0f, 0.0f), 140.0f, 0.0f, BadErr));
	TestFalse(TEXT("KNOWN-BAD-RED: Negative damping fails stability check"),
		USLBodycamCameraComponent::StepLookSpring(BadState, 1.0f / 60.0f, FVector2D(5.0f, 0.0f), 140.0f, -4.0f, BadErr));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPhase2EvidenceVisibilityTest,
	"SecondLook.Camera.EvidenceCamAndVisibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPhase2EvidenceVisibilityTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("Created transient world"), TestWorld);
	if (!TestWorld) return false;

	AStaticMeshActor* CamOnlyProp = TestWorld->SpawnActor<AStaticMeshActor>(FVector(100.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	TestNotNull(TEXT("Spawned CamOnly test prop"), CamOnlyProp);
	CamOnlyProp->Tags.Add(TEXT("SL_CamOnly"));
	CamOnlyProp->SetActorHiddenInGame(false); // Deliberately wrong before sync!

	USLBodycamCameraComponent* CamComp = NewObject<USLBodycamCameraComponent>(CamOnlyProp);
	CamComp->RegisterComponent();

	// Lowered Eye-View MUST hide all SL_CamOnly actors
	CamComp->RefreshCamOnlyActorsInWorld(false);
	TestTrue(TEXT("CamOnly actor hidden while Evidence Cam lowered"), CamOnlyProp->IsHidden());

	// Raised Evidence Cam reveals SL_CamOnly actors
	CamComp->RefreshCamOnlyActorsInWorld(true);
	TestFalse(TEXT("CamOnly actor visible when Evidence Cam raised"), CamOnlyProp->IsHidden());

	// KNOWN-BAD-RED: Verify state invariant detects leaked CamOnly actor when lowered
	CamComp->RefreshCamOnlyActorsInWorld(false);
	const bool bInvariantSafe = !(!CamComp->bCamOnlyChannelActive && !CamOnlyProp->IsHidden());
	TestTrue(TEXT("KNOWN-BAD-RED guard: CamOnly visibility never leaks into lowered Eye-View"), bInvariantSafe);

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPhase2AudioOcclusionHeadroomTest,
	"SecondLook.Audio.OcclusionAndHeadroom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPhase2AudioOcclusionHeadroomTest::RunTest(const FString& Parameters)
{
	// Verify slider mapping + <= -1 dBTP peak headroom across all 6 synthesized SFX buffers
	TestEqual(TEXT("Muted slider (0.0) maps to zero gain"), USLAudioEngine::SliderToLinearGain(0.0f), 0.0f);
	TestTrue(TEXT("Full slider capped <= -1 dBTP (0.89125)"), USLAudioEngine::SliderToLinearGain(1.0f) <= USLAudioEngine::MaxPeakHeadroomLinear + KINDA_SMALL_NUMBER);

	const int32 MaxAllowedPcm = FMath::CeilToInt(USLAudioEngine::MaxPeakHeadroomLinear * 32767.0f);
	const ESLProceduralSfx Cues[] = {
		ESLProceduralSfx::FlashlightClick,
		ESLProceduralSfx::DoorCreak,
		ESLProceduralSfx::FootstepWood,
		ESLProceduralSfx::FloorboardCreak,
		ESLProceduralSfx::UiTick,
		ESLProceduralSfx::HouseAmbience
	};

	for (ESLProceduralSfx Cue : Cues)
	{
		TArray<int16> Pcm;
		int32 PeakAbs = 0;
		TestTrue(TEXT("PCM synthesized with zero NaNs"), USLAudioEngine::SynthesizeSfxPcm16(Cue, Pcm, PeakAbs, false));
		TestTrue(TEXT("PCM non-empty"), Pcm.Num() > 64);
		TestTrue(TEXT("PCM peak respects -1 dBTP headroom ceiling"), PeakAbs <= MaxAllowedPcm);

		TArray<int16> MuffledPcm;
		int32 MuffledPeak = 0;
		TestTrue(TEXT("Occluded LPF PCM synthesized with zero NaNs"), USLAudioEngine::SynthesizeSfxPcm16(Cue, MuffledPcm, MuffledPeak, true));
		TestTrue(TEXT("Occluded LPF peak respects -1 dBTP ceiling"), MuffledPeak <= MaxAllowedPcm);
	}

	// Verify real solid wall occlusion across Foyer (-220,-200,140) <-> HallwayA (20,-200,140) in L_SuburbanHouse
	UPackage* MapPkg = LoadPackage(nullptr, TEXT("/Game/Maps/L_SuburbanHouse"), LOAD_None);
	UWorld* HouseWorld = MapPkg ? UWorld::FindWorldInPackage(MapPkg) : nullptr;
	if (TestNotNull(TEXT("Loaded L_SuburbanHouse for real audio occlusion trace"), HouseWorld))
	{
		const FVector FoyerPos(-220.0f, -200.0f, 140.0f);
		const FVector HallPos(20.0f, -200.0f, 140.0f);
		const float Occluded = USLAudioEngine::ComputeOcclusionFactor(HouseWorld, FoyerPos, HallPos, false);
		TestTrue(TEXT("Solid interior wall attenuates sound cleanly (< 0.50)"), Occluded < 0.50f);

		// KNOWN-BAD-RED: Broken unoccluded bypass returning 1.0 across solid wall must violate attenuation check
		const float UnoccludedBypass = USLAudioEngine::ComputeOcclusionFactor(HouseWorld, FoyerPos, HallPos, true);
		TestFalse(TEXT("KNOWN-BAD-RED: Unattenuated wall bypass (1.0) fails occlusion assertion"), UnoccludedBypass < 0.50f);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPhase2PauseAndUiLayoutTest,
	"SecondLook.UI.PauseMenuAndResolutionLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPhase2PauseAndUiLayoutTest::RunTest(const FString& Parameters)
{
	struct FResCase { float W; float H; };
	const FResCase Cases[] = {
		{ 1280.0f, 720.0f },
		{ 1920.0f, 1080.0f },
		{ 2560.0f, 1080.0f }
	};

	for (const FResCase& C : Cases)
	{
		const FSLHudLayoutSnapshot Snap = ASLHUD::ComputeResponsiveLayout(C.W, C.H);
		FString Err;
		TestTrue(FString::Printf(TEXT("Zero HUD overlap & in-bounds at %.0fx%.0f"), C.W, C.H),
			ASLHUD::ValidateLayoutNoOverlap(Snap, C.W, C.H, Err));
		if (!Err.IsEmpty()) AddError(Err);
	}

	// Verify pause menu input blocking invariant (KNOWN-BAD-RED) using initialized standalone GameInstance
	UGameInstance* TempGI = GEngine ? NewObject<UGameInstance>(GEngine) : nullptr;
	if (TestNotNull(TEXT("Allocated transient GameInstance"), TempGI))
	{
		TempGI->InitializeStandalone(NAME_None, nullptr);
		UWorld* TestWorld = TempGI->GetWorld();
		if (TestNotNull(TEXT("Initialized standalone world"), TestWorld))
		{
			TestWorld->GetWorldSettings()->DefaultGameMode = ASLGameMode::StaticClass();
			TestWorld->SetGameMode(FURL());
			ASLGameMode* GM = TestWorld->GetAuthGameMode<ASLGameMode>();
			ASLPlayerCharacter* Char = TestWorld->SpawnActor<ASLPlayerCharacter>();
			if (TestNotNull(TEXT("AuthGameMode spawned ASLGameMode"), GM) && TestNotNull(TEXT("Player pawn spawned"), Char))
			{
				GM->bPauseMenuOpen = true;
				TestTrue(TEXT("IsGameplayInputBlocked true while pause menu open"), Char->IsGameplayInputBlocked());

				const bool bLightBefore = Char->bFlashlightOn;
				Char->ToggleFlashlight();
				TestEqual(TEXT("KNOWN-BAD-RED: Flashlight toggle blocked during Pause"), Char->bFlashlightOn, bLightBefore);

				Char->SetEvidenceCamRaised(true);
				TestFalse(TEXT("KNOWN-BAD-RED: Raising Evidence Cam blocked during Pause"), Char->bEvidenceCamRaised);

				ASLDoorActor* Door = TestWorld->SpawnActor<ASLDoorActor>(FVector(120.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
				if (Door)
				{
					Char->SetActorLocation(FVector(0.0f, 0.0f, 0.0f));
					Char->TriggerInteract();
					TestFalse(TEXT("KNOWN-BAD-RED: TriggerInteract door toggle blocked during Pause"), Door->bIsOpen);
				}

				// Verify runtime Pause Menu click handling works even when AHUD::Canvas == nullptr!
				ASLHUD* TestHud = TestWorld->SpawnActor<ASLHUD>();
				if (TestNotNull(TEXT("Spawned ASLHUD for Canvas-null click test"), TestHud))
				{
					TestFalse(TEXT("AHUD::Canvas is nullptr between frames"), TestHud->IsCanvasActive());
					const FSLHudLayoutSnapshot Layout1080 = ASLHUD::ComputeResponsiveLayout(1920.0f, 1080.0f);
					const FVector2D HeadBobCenter = Layout1080.MenuButtons[3].Rect.GetCenter();
					const bool bPrevBob = GM->SaveState.Settings.bReduceHeadBob;
					TestTrue(TEXT("HandleMenuClick toggles HeadBob even when Canvas is nullptr"),
						TestHud->HandleMenuClick(HeadBobCenter, FVector2D(1920.0f, 1080.0f)));
					TestNotEqual(TEXT("bReduceHeadBob flipped cleanly after click"),
						GM->SaveState.Settings.bReduceHeadBob, bPrevBob);
					TestFalse(TEXT("Miss click outside panel returns false"),
						TestHud->HandleMenuClick(FVector2D(10.0f, 10.0f), FVector2D(1920.0f, 1080.0f)));
				}
			}
			GEngine->DestroyWorldContext(TestWorld);
			TestWorld->DestroyWorld(false);
		}
		TempGI->Shutdown();
	}

	return true;
}

#endif
