#include "SLEvidenceActor.h"
#include "SLAudioEngine.h"
#include "SLInvestigationDirector.h"
#include "SLPlayerCharacter.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

ASLEvidenceActor::ASLEvidenceActor()
{
	PrimaryActorTick.bCanEverTick = false;

	EvidenceRoot = CreateDefaultSubobject<USceneComponent>(TEXT("EvidenceRoot"));
	SetRootComponent(EvidenceRoot);

	EvidenceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EvidenceMesh"));
	EvidenceMesh->SetupAttachment(EvidenceRoot);
}

bool ASLEvidenceActor::InteractCollect(const ASLPlayerCharacter* Player, FString& OutFeedback)
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return false;
	}
	USLInvestigationDirector* Campaign = W->GetSubsystem<USLInvestigationDirector>();
	if (!Campaign)
	{
		return false;
	}

	const bool bInspected = Player && (Player->bHasUsedSensorThisRun || Player->bEvidenceCamRaised);
	if (Campaign->CollectEvidence(
		EvidenceId,
		MinRequiredAct,
		UnlocksAct,
		bIsSecretClue,
		bRequiresSensorInspection,
		bInspected,
		PromptTitle,
		NoteBody,
		OutFeedback))
	{
		bCollected = true;
		if (UGameInstance* GI = W->GetGameInstance())
		{
			if (USLAudioEngine* Audio = GI->GetSubsystem<USLAudioEngine>())
			{
				const FVector Pos = GetActorLocation();
				Audio->PlaySpatialCue(W, ESLProceduralSfx::UiTick, Pos, Player ? Player->GetActorLocation() : Pos, 0.85f);
			}
		}
		return true;
	}
	return false;
}

FString ASLEvidenceActor::GetInteractPrompt() const
{
	if (bCollected)
	{
		return FString::Printf(TEXT("[E] RE-READ: %s"), *PromptTitle);
	}
	return FString::Printf(TEXT("[E] %s"), *PromptTitle);
}

void ASLEvidenceActor::ResetEvidence()
{
	bCollected = false;
}
