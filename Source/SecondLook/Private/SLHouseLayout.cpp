#include "SLHouseLayout.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool ParseVec3Array(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FVector& OutVec)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj->TryGetArrayField(Key, Arr) || !Arr || Arr->Num() != 3)
		{
			return false;
		}
		OutVec.X = static_cast<float>((*Arr)[0]->AsNumber());
		OutVec.Y = static_cast<float>((*Arr)[1]->AsNumber());
		OutVec.Z = static_cast<float>((*Arr)[2]->AsNumber());
		return true;
	}
}

bool FSLHouseLayout::LoadFromJsonString(const FString& JsonText, FSLHouseLayoutSpec& OutSpec)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}

	OutSpec = FSLHouseLayoutSpec();
	double Num = 0.0;
	if (Root->TryGetNumberField(TEXT("capsule_radius_cm"), Num)) OutSpec.CapsuleRadiusCm = static_cast<float>(Num);
	if (Root->TryGetNumberField(TEXT("min_door_width_cm"), Num)) OutSpec.MinDoorWidthCm = static_cast<float>(Num);
	if (Root->TryGetNumberField(TEXT("min_door_height_cm"), Num)) OutSpec.MinDoorHeightCm = static_cast<float>(Num);

	const TArray<TSharedPtr<FJsonValue>>* RoomsArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("rooms"), RoomsArr) || !RoomsArr) return false;
	for (const TSharedPtr<FJsonValue>& Val : *RoomsArr)
	{
		const TSharedPtr<FJsonObject> RObj = Val->AsObject();
		if (!RObj.IsValid()) return false;
		FSLHouseRoomSpec Room;
		if (!RObj->TryGetStringField(TEXT("id"), Room.Id)) return false;
		RObj->TryGetStringField(TEXT("level"), Room.Level);
		if (!ParseVec3Array(RObj, TEXT("min"), Room.MinCm) || !ParseVec3Array(RObj, TEXT("max"), Room.MaxCm)) return false;
		OutSpec.Rooms.Add(Room);
	}

	const TArray<TSharedPtr<FJsonValue>>* ConnArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("connections"), ConnArr) || !ConnArr) return false;
	for (const TSharedPtr<FJsonValue>& Val : *ConnArr)
	{
		const TSharedPtr<FJsonObject> CObj = Val->AsObject();
		if (!CObj.IsValid()) return false;
		FSLHouseConnectionSpec Conn;
		if (!CObj->TryGetStringField(TEXT("id"), Conn.Id)) return false;
		if (!CObj->TryGetStringField(TEXT("room_a"), Conn.RoomA)) return false;
		if (!CObj->TryGetStringField(TEXT("room_b"), Conn.RoomB)) return false;
		if (!ParseVec3Array(CObj, TEXT("center"), Conn.CenterCm)) return false;
		CObj->TryGetStringField(TEXT("axis"), Conn.Axis);
		double W = 0.0, H = 0.0;
		if (!CObj->TryGetNumberField(TEXT("width_cm"), W) || !CObj->TryGetNumberField(TEXT("height_cm"), H)) return false;
		Conn.WidthCm = static_cast<float>(W);
		Conn.HeightCm = static_cast<float>(H);
		CObj->TryGetStringField(TEXT("door_type"), Conn.DoorType);
		CObj->TryGetBoolField(TEXT("locked"), Conn.bLocked);
		OutSpec.Connections.Add(Conn);
	}

	return true;
}

bool FSLHouseLayout::LoadFromFile(const FString& AbsPath, FSLHouseLayoutSpec& OutSpec)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *AbsPath))
	{
		return false;
	}
	return LoadFromJsonString(Text, OutSpec);
}

bool FSLHouseLayout::ValidateLayout(const FSLHouseLayoutSpec& Spec, FString& OutFailureReason)
{
	if (Spec.Rooms.Num() < 11)
	{
		OutFailureReason = FString::Printf(TEXT("Expected >= 11 rooms, found %d"), Spec.Rooms.Num());
		return false;
	}

	TSet<FString> RoomIds;
	for (const FSLHouseRoomSpec& R : Spec.Rooms)
	{
		if (R.Id.IsEmpty() || RoomIds.Contains(R.Id))
		{
			OutFailureReason = FString::Printf(TEXT("Invalid or duplicate room ID '%s'"), *R.Id);
			return false;
		}
		if (R.MaxCm.X <= R.MinCm.X || R.MaxCm.Y <= R.MinCm.Y || R.MaxCm.Z <= R.MinCm.Z)
		{
			OutFailureReason = FString::Printf(TEXT("Degenerate room bounds on '%s'"), *R.Id);
			return false;
		}
		RoomIds.Add(R.Id);
	}

	const float MinRequiredByCapsule = FMath::Max(Spec.MinDoorWidthCm, Spec.CapsuleRadiusCm * 2.0f + 50.0f);
	TMap<FString, TArray<FString>> Adj;
	for (const FString& Id : RoomIds) Adj.Add(Id, TArray<FString>());

	for (const FSLHouseConnectionSpec& C : Spec.Connections)
	{
		if (!RoomIds.Contains(C.RoomA) || !RoomIds.Contains(C.RoomB))
		{
			OutFailureReason = FString::Printf(TEXT("Connection '%s' references missing room '%s' or '%s'"), *C.Id, *C.RoomA, *C.RoomB);
			return false;
		}
		if (C.WidthCm < MinRequiredByCapsule)
		{
			OutFailureReason = FString::Printf(
				TEXT("Doorway '%s' width %.1f cm fails capsule clearance min %.1f cm (capsule r=%.1f cm)"),
				*C.Id, C.WidthCm, MinRequiredByCapsule, Spec.CapsuleRadiusCm);
			return false;
		}
		if (C.HeightCm < Spec.MinDoorHeightCm)
		{
			OutFailureReason = FString::Printf(
				TEXT("Doorway '%s' height %.1f cm below min %.1f cm"), *C.Id, C.HeightCm, Spec.MinDoorHeightCm);
			return false;
		}
		Adj[C.RoomA].Add(C.RoomB);
		Adj[C.RoomB].Add(C.RoomA);
	}

	// BFS reachability from Foyer across all 11 rooms
	const FString StartRoom = RoomIds.Contains(TEXT("Foyer")) ? TEXT("Foyer") : Spec.Rooms[0].Id;
	TSet<FString> Visited;
	TArray<FString> Queue;
	Queue.Add(StartRoom);
	Visited.Add(StartRoom);

	while (Queue.Num() > 0)
	{
		const FString Cur = Queue[0];
		Queue.RemoveAt(0);
		for (const FString& Next : Adj[Cur])
		{
			if (!Visited.Contains(Next))
			{
				Visited.Add(Next);
				Queue.Add(Next);
			}
		}
	}

	if (Visited.Num() != Spec.Rooms.Num())
	{
		OutFailureReason = FString::Printf(TEXT("Graph disconnected: reached %d/%d rooms from %s"), Visited.Num(), Spec.Rooms.Num(), *StartRoom);
		return false;
	}

	return true;
}
