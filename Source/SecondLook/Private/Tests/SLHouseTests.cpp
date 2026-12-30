#include "Misc/AutomationTest.h"
#include "SLDoorActor.h"
#include "SLHouseLayout.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLHouseClearanceAndGraphTest,
	"SecondLook.House.DoorClearanceAndGraph",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLHouseClearanceAndGraphTest::RunTest(const FString& Parameters)
{
	const FString SpecPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("RawAssets"), TEXT("house_layout_spec.json"));
	FSLHouseLayoutSpec Spec;
	if (!TestTrue(TEXT("house_layout_spec.json parses cleanly"), FSLHouseLayout::LoadFromFile(SpecPath, Spec)))
	{
		return false;
	}

	TestEqual(TEXT("House spec contains 11 rooms across 3 levels"), Spec.Rooms.Num(), 11);

	FString FailureReason;
	TestTrue(TEXT("All 11 rooms connected & capsule clearances pass (>= 110cm)"),
		FSLHouseLayout::ValidateLayout(Spec, FailureReason));
	if (!FailureReason.IsEmpty())
	{
		AddError(FailureReason);
	}

	// KNOWN-BAD-RED: Pinched 45cm doorway must fail capsule clearance (r=30cm -> dia=60cm)
	FSLHouseLayoutSpec BadWidthSpec = Spec;
	BadWidthSpec.Connections[0].WidthCm = 45.0f;
	FString BadWidthReason;
	TestFalse(TEXT("KNOWN-BAD-RED: 45cm doorway fails capsule clearance assertion"),
		FSLHouseLayout::ValidateLayout(BadWidthSpec, BadWidthReason));

	// KNOWN-BAD-RED: Disconnected FloodedBasement (removed stair link) must fail graph BFS
	FSLHouseLayoutSpec DisconnectedSpec = Spec;
	DisconnectedSpec.Connections.RemoveAll([](const FSLHouseConnectionSpec& C) {
		return C.RoomB == TEXT("FloodedBasement");
	});
	FString DisconnectedReason;
	TestFalse(TEXT("KNOWN-BAD-RED: disconnected room graph fails reachability test"),
		FSLHouseLayout::ValidateLayout(DisconnectedSpec, DisconnectedReason));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLHouseDoorHingeBoundsTest,
	"SecondLook.House.DoorHingeBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLHouseDoorHingeBoundsTest::RunTest(const FString& Parameters)
{
	ASLDoorActor* Door = NewObject<ASLDoorActor>();
	TestNotNull(TEXT("Door instance valid"), Door);
	if (!Door) return false;

	FString Err;
	TestTrue(TEXT("Default hinge bounds pass"), Door->ValidateHingeConfiguration(Err));

	// Verify Y-axis door world rotation (yaw=90) is preserved across SetPeekMode & SetDoorOpenFraction
	Door->GetRootComponent()->SetWorldRotation(FRotator(0.0f, 90.0f, 0.0f));
	TestTrue(TEXT("SetPeekMode activates 18 deg peek fraction"), Door->SetPeekMode(true));
	TestTrue(TEXT("Peek target angle matches ~18 deg"),
		FMath::IsNearlyEqual(Door->TargetOpenFraction * Door->MaxOpenAngleDeg, 18.0f, 0.1f));

	TestTrue(TEXT("Snap peek updates HingePivot relative to preserved DoorRoot yaw=90"),
		Door->SetDoorOpenFraction(Door->TargetOpenFraction, true));
	Door->GetRootComponent()->UpdateComponentToWorld();
	Door->HingePivot->UpdateComponentToWorld();
	Door->DoorLeafMesh->UpdateComponentToWorld();
	TestTrue(TEXT("DoorRoot world yaw stays 90.0 after HingePivot snap"),
		FMath::IsNearlyEqual(Door->GetRootComponent()->GetComponentRotation().Yaw, 90.0f, 0.25f));
	TestTrue(TEXT("HingePivot relative yaw is ~18.0"),
		FMath::IsNearlyEqual(Door->HingePivot->GetRelativeRotation().Yaw, 18.0f, 0.25f));
	TestTrue(TEXT("DoorLeafMesh world yaw equals 90 + 18 = 108.0"),
		FMath::IsNearlyEqual(Door->DoorLeafMesh->GetComponentRotation().Yaw, 108.0f, 0.25f));

	TestTrue(TEXT("SetDoorOpenFraction snaps cleanly to full open"), Door->SetDoorOpenFraction(1.0f, true));
	TestEqual(TEXT("Snapped angle == MaxOpenAngleDeg (105)"), Door->GetCurrentAngleDeg(), 105.0f);

	// KNOWN-BAD-RED: Out-of-range fraction and invalid max angle must fail cleanly
	TestFalse(TEXT("KNOWN-BAD-RED: negative open fraction (-0.25) rejected"),
		Door->SetDoorOpenFraction(-0.25f, true));
	TestFalse(TEXT("KNOWN-BAD-RED: over-unit open fraction (1.40) rejected"),
		Door->SetDoorOpenFraction(1.40f, true));

	Door->MaxOpenAngleDeg = 145.0f;
	FString BadAngleErr;
	TestFalse(TEXT("KNOWN-BAD-RED: MaxOpenAngleDeg 145 > 115 fails hinge check"),
		Door->ValidateHingeConfiguration(BadAngleErr));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSLHouseLiveMapVerificationTest,
	"SecondLook.House.LiveMapStairsDoorsAndLights",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSLHouseLiveMapVerificationTest::RunTest(const FString& Parameters)
{
	UPackage* MapPkg = LoadPackage(nullptr, TEXT("/Game/Maps/L_SuburbanHouse"), LOAD_None);
	UWorld* HouseWorld = MapPkg ? UWorld::FindWorldInPackage(MapPkg) : nullptr;
	if (!TestNotNull(TEXT("Loaded /Game/Maps/L_SuburbanHouse world"), HouseWorld))
	{
		return false;
	}

	bool bFoundMainRamp = false;
	bool bFoundBasementRamp = false;
	int32 DoorCount = 0;
	bool bFoundHallAClosetPeekDoor = false;
	int32 LevelShadowCastingLights = 0;

	for (TActorIterator<AActor> It(HouseWorld); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor) continue;
#if WITH_EDITOR
		const FString Label = Actor->GetActorLabel();
#else
		const FString Label = Actor->GetName();
#endif

		if (Label == TEXT("MainStairs_Ramp"))
		{
			bFoundMainRamp = true;
			const FBox Bounds = Actor->GetComponentsBoundingBox(true);
			TestTrue(TEXT("MainStairs_Ramp X within shaft [470, 670]"),
				Bounds.Min.X >= 470.0 && Bounds.Max.X <= 670.0);
			TestTrue(TEXT("MainStairs_Ramp Y within shaft [-375, 115] (not sticking outside house!)"),
				Bounds.Min.Y >= -375.0 && Bounds.Max.Y <= 115.0);
			TestTrue(TEXT("MainStairs_Ramp connects Ground Z<=15 to Upper Z>=305"),
				Bounds.Min.Z <= 15.0 && Bounds.Max.Z >= 305.0);
		}
		else if (Label == TEXT("BasementStairs_Ramp"))
		{
			bFoundBasementRamp = true;
			const FBox Bounds = Actor->GetComponentsBoundingBox(true);
			TestTrue(TEXT("BasementStairs_Ramp X within shaft [110, 310]"),
				Bounds.Min.X >= 110.0 && Bounds.Max.X <= 310.0);
			TestTrue(TEXT("BasementStairs_Ramp Y within shaft [-255, 215] (inside shaft!)"),
				Bounds.Min.Y >= -255.0 && Bounds.Max.Y <= 215.0);
			TestTrue(TEXT("BasementStairs_Ramp connects Basement Z<=-285 to Ground Z>=-15"),
				Bounds.Min.Z <= -285.0 && Bounds.Max.Z >= -15.0);
		}
		else if (const ASLDoorActor* Door = Cast<ASLDoorActor>(Actor))
		{
			DoorCount++;
			TestNotNull(TEXT("Spawned ASLDoorActor has DoorRoot"), Door->DoorRoot.Get());
			TestNotNull(TEXT("Spawned ASLDoorActor has HingePivot"), Door->HingePivot.Get());
			if (Door->DoorId == TEXT("D_Foyer_HallA") || Door->DoorId == TEXT("D_HallB_Closet"))
			{
				bFoundHallAClosetPeekDoor = true;
				const float WorldYaw = Door->DoorRoot->GetComponentRotation().Yaw;
				const float LeafYaw = Door->DoorLeafMesh->GetComponentRotation().Yaw;
				const float DeltaYaw = FMath::Abs(FMath::FindDeltaAngleDegrees(WorldYaw, LeafYaw));
				TestTrue(TEXT("Y-axis peek door keeps DoorRoot yaw ~90 deg"),
					FMath::IsNearlyEqual(FMath::UnwindDegrees(WorldYaw), 90.0f, 1.0f));
				TestTrue(TEXT("Y-axis peek door Leaf swings exactly ~18 deg from jamb"),
					FMath::IsNearlyEqual(DeltaYaw, 18.0f, 1.0f));
			}
		}

		TInlineComponentArray<ULightComponent*> Lights;
		Actor->GetComponents<ULightComponent>(Lights);
		for (ULightComponent* LC : Lights)
		{
			if (LC && LC->CastShadows)
			{
				LevelShadowCastingLights++;
			}
			// Verify downward/contained light radii never cross floor slabs
			if (const USpotLightComponent* SLC = Cast<USpotLightComponent>(LC))
			{
				const double Z = Actor->GetActorLocation().Z;
				if (Z < -10.0)
				{
					TestTrue(TEXT("Basement SpotLight origin below Z=-20 ceiling (no upward bleed)"), Z <= -25.0);
				}
				else if (Z >= 320.0 && Label != TEXT("Bulb_Stairwell"))
				{
					TestTrue(TEXT("Upper SpotLight bottom stays above Z=300 Ground ceiling"),
						Z - SLC->AttenuationRadius >= 298.0);
				}
				else if (Z > 0.0 && Z < 310.0)
				{
					TestTrue(TEXT("Ground SpotLight bottom stays clear of Basement (< -25)"),
						Z - SLC->AttenuationRadius >= -25.0);
				}
			}
			else if (const UPointLightComponent* PLC = Cast<UPointLightComponent>(LC))
			{
				if (Actor->GetActorLocation().Z < -50.0)
				{
					TestTrue(TEXT("Basement point bulb top stays below Z=0 slab (no floor bleed)"),
						Actor->GetActorLocation().Z + PLC->AttenuationRadius < -5.0);
				}
			}
		}
	}

	TestTrue(TEXT("Found MainStairs_Ramp in L_SuburbanHouse"), bFoundMainRamp);
	TestTrue(TEXT("Found BasementStairs_Ramp in L_SuburbanHouse"), bFoundBasementRamp);
	TestTrue(TEXT("Spawned >= 10 interactive doors"), DoorCount >= 10);
	TestTrue(TEXT("Verified Y-axis peek door alignment in L_SuburbanHouse"), bFoundHallAClosetPeekDoor);
	TestEqual(TEXT("Level practical/sky lights cast 0 dynamic shadows (flashlight-only budget)"),
		LevelShadowCastingLights, 0);

	return true;
}

#endif
