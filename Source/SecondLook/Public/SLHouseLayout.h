#pragma once

#include "CoreMinimal.h"

struct SECONDLOOK_API FSLHouseRoomSpec
{
	FString Id;
	FString Level;
	FVector MinCm = FVector::ZeroVector;
	FVector MaxCm = FVector::ZeroVector;
};

struct SECONDLOOK_API FSLHouseConnectionSpec
{
	FString Id;
	FString RoomA;
	FString RoomB;
	FVector CenterCm = FVector::ZeroVector;
	FString Axis;
	float WidthCm = 0.0f;
	float HeightCm = 0.0f;
	FString DoorType;
	bool bLocked = false;
};

struct SECONDLOOK_API FSLHouseLayoutSpec
{
	float CapsuleRadiusCm = 30.0f;
	float MinDoorWidthCm = 110.0f;
	float MinDoorHeightCm = 230.0f;
	TArray<FSLHouseRoomSpec> Rooms;
	TArray<FSLHouseConnectionSpec> Connections;
};

/** Loads RawAssets/house_layout_spec.json and validates room graph connectivity & capsule clearances. */
class SECONDLOOK_API FSLHouseLayout
{
public:
	static bool LoadFromJsonString(const FString& JsonText, FSLHouseLayoutSpec& OutSpec);
	static bool LoadFromFile(const FString& AbsPath, FSLHouseLayoutSpec& OutSpec);
	static bool ValidateLayout(const FSLHouseLayoutSpec& Spec, FString& OutFailureReason);

	/** Built-in canonical 11-room, 15-connection house layout fallback safe for headless tests and Shipping .pak builds. */
	static FSLHouseLayoutSpec GetDefaultHouseSpec();

	/** Returns the room id containing WorldPos (prefers inner rooms like Study before HallwayB), or empty if none. */
	static FString FindRoomContainingPoint(const FSLHouseLayoutSpec& Spec, const FVector& WorldPos);

	/** BFS doorway-center waypoints from StartRoom to TargetRoom across all 3 house levels. */
	static bool FindShortestDoorwayPath(
		const FSLHouseLayoutSpec& Spec,
		const FString& StartRoom,
		const FString& TargetRoom,
		TArray<FVector>& OutWaypoints);
};
