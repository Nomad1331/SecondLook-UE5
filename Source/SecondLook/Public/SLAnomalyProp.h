#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLTypes.h"
#include "SLAnomalyProp.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class USLGazePerceptionComponent;
class ASLDoorActor;

UENUM(BlueprintType)
enum class ESLAnomalyKind : uint8
{
	PortraitSwap         UMETA(DisplayName = "Portrait Texture/Tilt Swap"),
	FurnitureDisplacement UMETA(DisplayName = "Furniture Look-Away Shift"),
	DoorBehindShift      UMETA(DisplayName = "Silent Behind-Player Door Shift"),
	HallwayStretchMarker UMETA(DisplayName = "Hallway Contradiction Shift")
};

/**
 * Look-away anomaly actor strictly gated by USLGazePerceptionComponent::CanSafelyMutate.
 */
UCLASS()
class SECONDLOOK_API ASLAnomalyProp : public AActor
{
	GENERATED_BODY()

public:
	ASLAnomalyProp();

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Anomaly")
	TObjectPtr<USceneComponent> PropRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Anomaly")
	TObjectPtr<UStaticMeshComponent> PropMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Anomaly")
	TObjectPtr<USLGazePerceptionComponent> Perception;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	FString AnomalyId = TEXT("Anomaly");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	ESLAnomalyKind AnomalyKind = ESLAnomalyKind::PortraitSwap;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	TObjectPtr<UMaterialInterface> NormalMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	TObjectPtr<UMaterialInterface> ShiftedMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	FVector NormalRelativeOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	FVector ShiftedRelativeOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	FRotator NormalRelativeRot = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	FRotator ShiftedRelativeRot = FRotator::ZeroRotator;

	/** Max allowed displacement distance inside room nav clearance check (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	float MaxAllowedShiftCm = 140.0f;

	/** Optional DoorId matching an ASLDoorActor in level (for DoorBehindShift). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	FString TargetDoorId;

	/** Target open fraction (0..1) applied to TargetDoor when shifted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	float DoorShiftFraction = 0.68f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	bool bShiftOnce = true;

	/** When true, player must directly or peripherally observe this prop once before it can shift on look-away. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	bool bRequireSeenOnceBeforeShift = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Anomaly")
	bool bHasBeenSeenOnce = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Anomaly")
	int32 DirectorPriority = 0;

	/** Safety flag: MUST remain false in shipping; enabling true fails ValidateSafetyInvariant (KNOWN-BAD-RED). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Safety")
	bool bAllowSwapWhileWatched = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Anomaly")
	bool bIsShifted = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Anomaly")
	int32 ShiftCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Anomaly")
	int32 BlockedWhileWatchedCount = 0;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Anomaly")
	void BindObservedTarget();

	/** Attempts to mutate state cleanly; strictly returns false if observed or nav-unsafe. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|Anomaly")
	bool TryShiftWhileUnobserved(
		const FVector& ViewerEyeLoc,
		const FVector& ViewerForward,
		const AActor* ViewerActor = nullptr,
		bool bEnforceRenderHistory = true);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Anomaly")
	void ResetAnomaly();

	UFUNCTION(BlueprintPure, Category = "SecondLook|Safety")
	bool ValidateSafetyInvariant(FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|Safety")
	bool ValidateNavClearance(UWorld* World, FString& OutError) const;

private:
	void ApplyVisualState(bool bNextShifted);
	ASLDoorActor* ResolveTargetDoor() const;
};
