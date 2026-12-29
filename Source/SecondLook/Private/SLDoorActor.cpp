#include "SLDoorActor.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"

ASLDoorActor::ASLDoorActor()
{
	PrimaryActorTick.bCanEverTick = true;

	DoorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DoorRoot"));
	RootComponent = DoorRoot;

	HingePivot = CreateDefaultSubobject<USceneComponent>(TEXT("HingePivot"));
	HingePivot->SetupAttachment(DoorRoot);

	DoorLeafMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorLeafMesh"));
	DoorLeafMesh->SetupAttachment(HingePivot);
	DoorLeafMesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void ASLDoorActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!FMath::IsNearlyEqual(CurrentOpenFraction, TargetOpenFraction, 0.001f))
	{
		CurrentOpenFraction = FMath::FInterpTo(CurrentOpenFraction, TargetOpenFraction, DeltaTime, HingeInterpSpeed);
		if (FMath::IsNearlyEqual(CurrentOpenFraction, TargetOpenFraction, 0.002f))
		{
			CurrentOpenFraction = TargetOpenFraction;
		}
		if (HingePivot)
		{
			HingePivot->SetRelativeRotation(FRotator(0.0f, GetCurrentAngleDeg() * SwingSign, 0.0f));
		}
	}
}

bool ASLDoorActor::ToggleDoor()
{
	if (bLocked)
	{
		return false;
	}
	bIsPeeking = false;
	bIsOpen = !bIsOpen;
	return SetDoorOpenFraction(bIsOpen ? 1.0f : 0.0f, false);
}

bool ASLDoorActor::SetPeekMode(bool bPeek)
{
	if (bLocked)
	{
		return false;
	}
	bIsPeeking = bPeek;
	if (!bPeek)
	{
		bIsOpen = false;
		return SetDoorOpenFraction(0.0f, false);
	}
	bIsOpen = true;
	const float MaxAngle = FMath::Clamp(MaxOpenAngleDeg, 30.0f, 115.0f);
	const float PeekFraction = FMath::Clamp(PeekAngleDeg / MaxAngle, 0.0f, 1.0f);
	return SetDoorOpenFraction(PeekFraction, false);
}

bool ASLDoorActor::SetDoorOpenFraction(float NewFraction, bool bSnap)
{
	if (NewFraction < 0.0f || NewFraction > 1.0f || !FMath::IsFinite(NewFraction))
	{
		return false;
	}
	FString ConfigError;
	if (!ValidateHingeConfiguration(ConfigError))
	{
		return false;
	}

	TargetOpenFraction = NewFraction;
	bIsOpen = TargetOpenFraction > 0.01f;
	if (bSnap)
	{
		CurrentOpenFraction = TargetOpenFraction;
		if (HingePivot)
		{
			HingePivot->SetRelativeRotation(FRotator(0.0f, GetCurrentAngleDeg() * SwingSign, 0.0f));
		}
	}
	return true;
}

bool ASLDoorActor::ValidateHingeConfiguration(FString& OutError) const
{
	if (MaxOpenAngleDeg < 45.0f || MaxOpenAngleDeg > 115.0f)
	{
		OutError = FString::Printf(TEXT("MaxOpenAngleDeg %.1f out of valid [45, 115] bounds"), MaxOpenAngleDeg);
		return false;
	}
	if (PeekAngleDeg < 5.0f || PeekAngleDeg > 35.0f || PeekAngleDeg >= MaxOpenAngleDeg)
	{
		OutError = FString::Printf(TEXT("PeekAngleDeg %.1f invalid"), PeekAngleDeg);
		return false;
	}
	return true;
}

float ASLDoorActor::GetCurrentAngleDeg() const
{
	return CurrentOpenFraction * MaxOpenAngleDeg;
}

FString ASLDoorActor::GetInteractPrompt() const
{
	if (bLocked) return TEXT("[E] Locked");
	if (bIsOpen) return TEXT("[E] Close Door");
	return TEXT("[E] Open Door");
}
