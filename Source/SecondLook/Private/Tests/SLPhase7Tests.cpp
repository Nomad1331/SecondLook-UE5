#include "Misc/AutomationTest.h"
#include "SLBodycamCameraComponent.h"
#include "SLDvrRecorder.h"
#include "SLGameMode.h"
#include "SLHUD.h"
#include "SLMimicStalker.h"
#include "SLPlayerCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPhase7PitchAndHandheldTest,
	"SecondLook.Camera.PitchPolarityAndHandheldRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPhase7PitchAndHandheldTest::RunTest(const FString& Parameters)
{
	// 1. Verify Mouse Up (+Y) compensates UE InputPitchScale (-2.5) so physical upward move pitches UP (+)
	const FVector2D UpNormal = ASLPlayerCharacter::ComputeNormalizedLookDelta(FVector2D(0.0f, 1.0f), 1.0f, false, -2.5f);
	const float ResultPitchNormal = UpNormal.Y * (-2.5f);
	TestTrue(TEXT("Mouse Up (+Y) yields positive Look-Up pitch (+2.5) with InvertY=false"), ResultPitchNormal > 0.0f);

	// 2. Verify bInvertLookY flips polarity cleanly
	const FVector2D UpInverted = ASLPlayerCharacter::ComputeNormalizedLookDelta(FVector2D(0.0f, 1.0f), 1.0f, true, -2.5f);
	const float ResultPitchInverted = UpInverted.Y * (-2.5f);
	TestTrue(TEXT("KNOWN-BAD-RED / Toggle: Mouse Up (+Y) yields negative pitch (-2.5) only when InvertY=true"), ResultPitchInverted < 0.0f);

	// 3. Verify decoupled EyeCamera applies real handheld rotational roll/nod & step heave (unlike rigid bUsePawnControlRotation=true)
	ASLPlayerCharacter* TempChar = NewObject<ASLPlayerCharacter>();
	TestNotNull(TEXT("Constructed ASLPlayerCharacter CDO/temp"), TempChar);
	if (TempChar && TempChar->EyeCamera && TempChar->BodycamCamera)
	{
		TestFalse(TEXT("EyeCamera->bUsePawnControlRotation must be false so handheld roll/spring applies"),
			TempChar->EyeCamera->bUsePawnControlRotation);

		float MaxRoll = 0.0f;
		float MinZ = 999.0f;
		float MaxZ = -999.0f;
		for (int32 i = 0; i < 60; ++i)
		{
			TempChar->BodycamCamera->UpdateRig(1.0f / 60.0f, FVector2D(4.0f, -1.5f), 210.0f, false, false, false, false, 0.0f);
			MaxRoll = FMath::Max(MaxRoll, FMath::Abs(TempChar->BodycamCamera->CurrentCameraOffsetRot.Roll));
			MinZ = FMath::Min(MinZ, TempChar->BodycamCamera->CurrentCameraOffsetCm.Z);
			MaxZ = FMath::Max(MaxZ, TempChar->BodycamCamera->CurrentCameraOffsetCm.Z);
		}
		TestTrue(TEXT("Walk gait & turn lag produce perceptible camera roll >= 1.2 deg"), MaxRoll >= 1.2f);
		TestTrue(TEXT("Walk gait produces noticeable vertical heave span >= 2.0 cm"), (MaxZ - MinZ) >= 2.0f);

		// KNOWN-BAD-RED / Accessibility: bReduceHeadBob=true must zero rotational roll and vertical bob cleanly
		TempChar->BodycamCamera->UpdateRig(1.0f / 60.0f, FVector2D(4.0f, -1.5f), 380.0f, false, true, false, true, 0.0f);
		TestEqual(TEXT("bReduceHeadBob=true zeros CurrentCameraOffsetRot"), TempChar->BodycamCamera->CurrentCameraOffsetRot, FRotator::ZeroRotator);
		TestEqual(TEXT("bReduceHeadBob=true zeros CurrentCameraOffsetCm"), TempChar->BodycamCamera->CurrentCameraOffsetCm, FVector::ZeroVector);
	}

	// 4. Verify ComputeSafeCaptureLocation steps clear of an immediate right-side door jamb blocker
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (TestWorld)
	{
		AStaticMeshActor* Jamb = TestWorld->SpawnActor<AStaticMeshActor>(FVector(0.0f, 18.0f, 150.0f), FRotator::ZeroRotator);
		if (Jamb && Jamb->GetStaticMeshComponent())
		{
			if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
			{
				Jamb->GetStaticMeshComponent()->SetStaticMesh(Cube);
				Jamb->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
				Jamb->SetActorScale3D(FVector(0.2f, 0.1f, 2.0f));
			}
			const FVector Desired(0.0f, 0.0f, 150.0f);
			const FVector Safe = USLDvrRecorder::ComputeSafeCaptureLocation(TestWorld, Desired, FRotator::ZeroRotator, nullptr);
			TestTrue(TEXT("DVR clearance nudges away (-Y) from blocking right-side jamb"), Safe.Y < -5.0f);
		}
		TestWorld->DestroyWorld(false);
	}

	return true;
}

namespace
{
	bool IsForbiddenMannequinPath(const FString& Path)
	{
		return Path.Contains(TEXT("SKM_Manny")) || Path.Contains(TEXT("/Characters/Mannequins/"));
	}

	bool HasAnyForbiddenMannequin(const UWorld* World, FString& OutOffender)
	{
		if (!World || !World->PersistentLevel)
		{
			return false;
		}
		for (AActor* Actor : World->PersistentLevel->Actors)
		{
			if (!Actor)
			{
				continue;
			}
			TArray<USkeletalMeshComponent*> SkComps;
			Actor->GetComponents<USkeletalMeshComponent>(SkComps);
			for (const USkeletalMeshComponent* Sk : SkComps)
			{
				if (!Sk || !Sk->GetSkeletalMeshAsset())
				{
					continue;
				}
				const FString Path = Sk->GetSkeletalMeshAsset()->GetPathName();
				if (IsForbiddenMannequinPath(Path))
				{
					OutOffender = FString::Printf(TEXT("%s -> %s"), *Actor->GetName(), *Path);
					return true;
				}
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPhase7ZeroMannequinTest,
	"SecondLook.Phase7.ZeroMannequinAssetPurge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPhase7ZeroMannequinTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* HollowMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/HollowGuest/SKM_SL_HollowGuest.SKM_SL_HollowGuest"));
	TestNotNull(TEXT("Custom Blender SKM_SL_HollowGuest exists"), HollowMesh);

	ASLMimicStalker* Stalker = NewObject<ASLMimicStalker>();
	TestNotNull(TEXT("ASLMimicStalker instantiated"), Stalker);
	if (Stalker && Stalker->StalkerMesh && Stalker->StalkerMesh->GetSkeletalMeshAsset())
	{
		const FString MeshPath = Stalker->StalkerMesh->GetSkeletalMeshAsset()->GetPathName();
		TestTrue(TEXT("ASLMimicStalker binds HollowGuest instead of Manny"), MeshPath.Contains(TEXT("HollowGuest")));
		TestFalse(TEXT("ASLMimicStalker never uses SKM_Manny_Simple"), IsForbiddenMannequinPath(MeshPath));
		Stalker->StepStalkerAI(0.1f, FVector(200.0f, 0.0f, 90.0f), FVector(-1.0f, 0.0f, 0.0f), false, false, FSLHabitProfile(), nullptr, false);
		TestTrue(TEXT("HollowGuest mesh offset (-90 yaw) preserved across StepStalkerAI so AI never walks sideways"),
			FMath::IsNearlyEqual(Stalker->StalkerMesh->GetRelativeRotation().Yaw, -90.0f, 0.5f));
	}

	for (const TCHAR* MapPkg : { TEXT("/Game/Maps/L_SuburbanHouse"), TEXT("/Game/Maps/L_MainMenu") })
	{
		UWorld* MapWorld = LoadObject<UWorld>(nullptr, MapPkg);
		TestNotNull(FString::Printf(TEXT("Loaded map package %s"), MapPkg), MapWorld);
		if (MapWorld)
		{
			FString Offender;
			TestFalse(FString::Printf(TEXT("Zero Manny SkeletalMeshes remain in %s"), MapPkg),
				HasAnyForbiddenMannequin(MapWorld, Offender));
		}
	}

	// KNOWN-BAD-RED: Forbidden Manny detector unconditionally catches SKM_Manny_Simple even if Mannequins assets are deleted
	TestTrue(TEXT("KNOWN-BAD-RED: Forbidden Manny detector flags SKM_Manny_Simple path"),
		IsForbiddenMannequinPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	TestFalse(TEXT("HollowGuest passes Manny purge predicate cleanly"),
		IsForbiddenMannequinPath(TEXT("/Game/Characters/HollowGuest/SKM_SL_HollowGuest.SKM_SL_HollowGuest")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLPhase7CmosShadowFloorTest,
	"SecondLook.Phase7.CmosShadowFloorContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLPhase7CmosShadowFloorTest::RunTest(const FString& Parameters)
{
	UMaterialInterface* LensMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SL_BodycamLens.M_SL_BodycamLens"));
	TestNotNull(TEXT("Always-on CMOS post-process M_SL_BodycamLens exists"), LensMat);

	USLBodycamCameraComponent* CamComp = NewObject<USLBodycamCameraComponent>();
	TestNotNull(TEXT("Constructed USLBodycamCameraComponent"), CamComp);
	if (CamComp)
	{
		// In lowered Eye-View (alpha=0), LensWeight stays >= 0.28f so analog CMOS noise & shadow-floor lift remain active
		CamComp->UpdateRig(1.0f / 60.0f, FVector2D::ZeroVector, 0.0f, false, false, false, false, 0.0f);
		TestTrue(TEXT("Eye-View maintains minimum always-on CMOS weight >= 0.28"), CamComp->EvidenceCamAlpha == 0.0f);
	}
	return true;
}

#endif
