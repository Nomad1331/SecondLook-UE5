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

FSLHouseLayoutSpec FSLHouseLayout::GetDefaultHouseSpec()
{
	FSLHouseLayoutSpec S;
	S.CapsuleRadiusCm = 30.0f;
	S.MinDoorWidthCm = 110.0f;
	S.MinDoorHeightCm = 230.0f;

	auto AddRoom = [&S](const TCHAR* Id, const TCHAR* Level, const FVector& MinV, const FVector& MaxV)
	{
		FSLHouseRoomSpec R;
		R.Id = Id; R.Level = Level; R.MinCm = MinV; R.MaxCm = MaxV;
		S.Rooms.Add(R);
	};
	auto AddConn = [&S](const TCHAR* Id, const TCHAR* A, const TCHAR* B, const FVector& Ctr, const TCHAR* Axis, float W, float H, const TCHAR* Type, bool bLock)
	{
		FSLHouseConnectionSpec C;
		C.Id = Id; C.RoomA = A; C.RoomB = B; C.CenterCm = Ctr; C.Axis = Axis;
		C.WidthCm = W; C.HeightCm = H; C.DoorType = Type; C.bLocked = bLock;
		S.Connections.Add(C);
	};

	AddRoom(TEXT("Foyer"), TEXT("Ground"), FVector(-600, -550, 0), FVector(-100, -100, 300));
	AddRoom(TEXT("LivingRoom"), TEXT("Ground"), FVector(-600, -100, 0), FVector(-100, 550, 300));
	AddRoom(TEXT("HallwayA"), TEXT("Ground"), FVector(-100, -550, 0), FVector(480, 250, 300));
	AddRoom(TEXT("Dining"), TEXT("Ground"), FVector(-100, 250, 0), FVector(300, 550, 300));
	AddRoom(TEXT("Kitchen"), TEXT("Ground"), FVector(300, 120, 0), FVector(660, 550, 300));
	AddRoom(TEXT("Closet"), TEXT("Upper"), FVector(-600, -550, 320), FVector(-100, -100, 620));
	AddRoom(TEXT("MasterBedroom"), TEXT("Upper"), FVector(-600, -100, 320), FVector(-100, 550, 620));
	AddRoom(TEXT("HallwayB"), TEXT("Upper"), FVector(-100, -550, 320), FVector(480, 280, 620));
	AddRoom(TEXT("Study"), TEXT("Upper"), FVector(180, -550, 320), FVector(480, 100, 620));
	AddRoom(TEXT("Bathroom"), TEXT("Upper"), FVector(180, 280, 320), FVector(660, 550, 620));
	AddRoom(TEXT("FloodedBasement"), TEXT("Basement"), FVector(-600, -550, -300), FVector(660, 550, -20));

	AddConn(TEXT("D_Foyer_Living"), TEXT("Foyer"), TEXT("LivingRoom"), FVector(-350, -100, 0), TEXT("X"), 120, 230, TEXT("Hinged"), false);
	AddConn(TEXT("D_Foyer_HallA"), TEXT("Foyer"), TEXT("HallwayA"), FVector(-100, -320, 0), TEXT("Y"), 120, 230, TEXT("Hinged"), false);
	AddConn(TEXT("D_Living_HallA"), TEXT("LivingRoom"), TEXT("HallwayA"), FVector(-100, 120, 0), TEXT("Y"), 120, 230, TEXT("Hinged"), false);
	AddConn(TEXT("A_Living_Dining"), TEXT("LivingRoom"), TEXT("Dining"), FVector(-100, 400, 0), TEXT("Y"), 140, 250, TEXT("Arch"), false);
	AddConn(TEXT("A_HallA_Dining"), TEXT("HallwayA"), TEXT("Dining"), FVector(10, 250, 0), TEXT("X"), 120, 250, TEXT("Arch"), false);
	AddConn(TEXT("A_Dining_Kitchen"), TEXT("Dining"), TEXT("Kitchen"), FVector(300, 400, 0), TEXT("Y"), 140, 250, TEXT("Arch"), false);
	AddConn(TEXT("D_HallA_Kitchen"), TEXT("HallwayA"), TEXT("Kitchen"), FVector(390, 120, 0), TEXT("X"), 120, 230, TEXT("Hinged"), false);
	AddConn(TEXT("D_HallA_Basement"), TEXT("HallwayA"), TEXT("FloodedBasement"), FVector(210, -260, 0), TEXT("X"), 120, 230, TEXT("StairDoor"), false);
	AddConn(TEXT("S_HallA_HallB"), TEXT("HallwayA"), TEXT("HallwayB"), FVector(570, -360, 0), TEXT("Y"), 180, 280, TEXT("Stairs"), false);
	AddConn(TEXT("D_HallB_Closet"), TEXT("HallwayB"), TEXT("Closet"), FVector(-100, -320, 320), TEXT("Y"), 120, 230, TEXT("ClosetSlatted"), false);
	AddConn(TEXT("D_Closet_Master"), TEXT("Closet"), TEXT("MasterBedroom"), FVector(-350, -100, 320), TEXT("X"), 120, 230, TEXT("ClosetSlatted"), false);
	AddConn(TEXT("D_HallB_Master"), TEXT("HallwayB"), TEXT("MasterBedroom"), FVector(-100, 160, 320), TEXT("Y"), 120, 230, TEXT("Hinged"), false);
	AddConn(TEXT("D_HallB_Study"), TEXT("HallwayB"), TEXT("Study"), FVector(180, -240, 320), TEXT("Y"), 120, 230, TEXT("Hinged"), false);
	AddConn(TEXT("D_Landing_Study"), TEXT("HallwayB"), TEXT("Study"), FVector(330, 100, 320), TEXT("X"), 120, 230, TEXT("Hinged"), false);
	AddConn(TEXT("D_HallB_Bathroom"), TEXT("HallwayB"), TEXT("Bathroom"), FVector(360, 280, 320), TEXT("X"), 120, 230, TEXT("Hinged"), false);
	return S;
}

FString FSLHouseLayout::FindRoomContainingPoint(const FSLHouseLayoutSpec& Spec, const FVector& WorldPos)
{
	FString BestRoom;
	float BestVolume = FLT_MAX;
	for (const FSLHouseRoomSpec& R : Spec.Rooms)
	{
		if (WorldPos.X >= R.MinCm.X && WorldPos.X <= R.MaxCm.X &&
			WorldPos.Y >= R.MinCm.Y && WorldPos.Y <= R.MaxCm.Y &&
			WorldPos.Z >= (R.MinCm.Z - 20.0f) && WorldPos.Z <= (R.MaxCm.Z + 20.0f))
		{
			const FVector Size = R.MaxCm - R.MinCm;
			const float Vol = Size.X * Size.Y * Size.Z;
			if (Vol < BestVolume)
			{
				BestVolume = Vol;
				BestRoom = R.Id;
			}
		}
	}
	// Map stairwell landing corridor smoothly to HallwayA/HallwayB if on stair treads
	if (BestRoom.IsEmpty() && WorldPos.X >= 480.0f && WorldPos.X <= 660.0f && WorldPos.Y >= -360.0f && WorldPos.Y <= 280.0f)
	{
		BestRoom = (WorldPos.Z >= 180.0f) ? TEXT("HallwayB") : TEXT("HallwayA");
	}
	return BestRoom;
}

bool FSLHouseLayout::FindShortestDoorwayPath(
	const FSLHouseLayoutSpec& Spec,
	const FString& StartRoom,
	const FString& TargetRoom,
	TArray<FVector>& OutWaypoints)
{
	OutWaypoints.Reset();
	if (StartRoom.IsEmpty() || TargetRoom.IsEmpty())
	{
		return false;
	}

	auto RoomCenter = [&Spec](const FString& Id) -> FVector
	{
		for (const FSLHouseRoomSpec& R : Spec.Rooms)
		{
			if (R.Id == Id)
			{
				return FVector(0.5f * (R.MinCm.X + R.MaxCm.X), 0.5f * (R.MinCm.Y + R.MaxCm.Y), R.MinCm.Z);
			}
		}
		return FVector::ZeroVector;
	};

	if (StartRoom == TargetRoom)
	{
		OutWaypoints.Add(RoomCenter(TargetRoom));
		return true;
	}

	TMap<FString, FString> ParentRoom;
	TMap<FString, FVector> ViaDoorPos;
	TSet<FString> Visited;
	TArray<FString> Queue;
	Queue.Add(StartRoom);
	Visited.Add(StartRoom);

	bool bFound = false;
	while (Queue.Num() > 0)
	{
		const FString Cur = Queue[0];
		Queue.RemoveAt(0);
		if (Cur == TargetRoom)
		{
			bFound = true;
			break;
		}
		for (const FSLHouseConnectionSpec& C : Spec.Connections)
		{
			FString Next;
			if (C.RoomA == Cur) Next = C.RoomB;
			else if (C.RoomB == Cur) Next = C.RoomA;
			if (!Next.IsEmpty() && !Visited.Contains(Next))
			{
				Visited.Add(Next);
				ParentRoom.Add(Next, Cur);
				ViaDoorPos.Add(Next, C.CenterCm);
				Queue.Add(Next);
			}
		}
	}

	if (!bFound)
	{
		return false;
	}

	TArray<FVector> Rev;
	Rev.Add(RoomCenter(TargetRoom));
	FString Trace = TargetRoom;
	while (Trace != StartRoom)
	{
		if (const FVector* DoorLoc = ViaDoorPos.Find(Trace))
		{
			Rev.Add(*DoorLoc);
		}
		if (const FString* P = ParentRoom.Find(Trace))
		{
			Trace = *P;
		}
		else
		{
			break;
		}
	}

	for (int32 i = Rev.Num() - 1; i >= 0; --i)
	{
		OutWaypoints.Add(Rev[i]);
	}
	return OutWaypoints.Num() > 0;
}
