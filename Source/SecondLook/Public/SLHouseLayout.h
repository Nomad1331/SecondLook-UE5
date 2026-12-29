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
};
