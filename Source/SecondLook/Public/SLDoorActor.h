#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SLDoorActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;

/** Hinged suburban interior door with smooth spring interpolation & peek crack mode [E]. */
UCLASS()
class SECONDLOOK_API ASLDoorActor : public AActor
{
	GENERATED_BODY()

public:
	ASLDoorActor();

	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Door")
	TObjectPtr<USceneComponent> DoorRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Door")
	TObjectPtr<USceneComponent> HingePivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SecondLook|Door")
	TObjectPtr<UStaticMeshComponent> DoorLeafMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Door")
	FString DoorId = TEXT("Door");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Door")
	float MaxOpenAngleDeg = 105.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Door")
	float PeekAngleDeg = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Door")
	float SwingSign = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Door")
	float HingeInterpSpeed = 7.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SecondLook|Door")
	bool bLocked = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Door")
	bool bIsOpen = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Door")
	bool bIsPeeking = false;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Door")
	float TargetOpenFraction = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|Door")
	float CurrentOpenFraction = 0.0f;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Door")
	bool ToggleDoor();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Door")
	bool SetPeekMode(bool bPeek);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Door")
	bool SetDoorOpenFraction(float NewFraction, bool bSnap = false);

	UFUNCTION(BlueprintPure, Category = "SecondLook|Door")
	bool ValidateHingeConfiguration(FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|Door")
	float GetCurrentAngleDeg() const;

	UFUNCTION(BlueprintPure, Category = "SecondLook|Door")
	FString GetInteractPrompt() const;
};
