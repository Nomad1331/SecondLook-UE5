#include "SLGameMode.h"
#include "SLAnomalyProp.h"
#include "SLDvrRecorder.h"
#include "SLHUD.h"
#include "SLMimicStalker.h"
#include "SLPerceptionDirector.h"
#include "SLPlayerCharacter.h"
#include "SLPlayerController.h"
#include "SLSaveSystem.h"
#include "SecondLook.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

ASLGameMode::ASLGameMode()
{
	DefaultPawnClass = ASLPlayerCharacter::StaticClass();
	PlayerControllerClass = ASLPlayerController::StaticClass();
	HUDClass = ASLHUD::StaticClass();
}

void ASLGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (FSLSaveSystem::LoadDefensive(SaveState))
	{
		UE_LOG(LogSecondLook, Log, TEXT("Loaded save slot cleanly (Act %d, Seed %d)"), SaveState.CurrentAct, SaveState.RunSeed);
	}
	SetPauseMenuOpen(false);
}

bool ASLGameMode::SaveCurrentState()
{
	return FSLSaveSystem::SaveAtomic(SaveState);
}

void ASLGameMode::SetPauseMenuOpen(bool bOpen)
{
	bPauseMenuOpen = bOpen;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		PC->bShowMouseCursor = bOpen;
		if (bOpen)
		{
			PC->SetInputMode(FInputModeGameAndUI());
		}
		else
		{
			PC->SetInputMode(FInputModeGameOnly());
		}
	}
}

void ASLGameMode::ResetRunForRetry()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<ASLPlayerCharacter> It(World); It; ++It)
	{
		if (ASLPlayerCharacter* Player = *It)
		{
			if (Player->DvrRecorder)
			{
				Player->DvrRecorder->ClearBuffer();
			}
			Player->SetEvidenceCamRaised(false);
			Player->SetDvrScrubActive(false);
		}
	}

	for (TActorIterator<ASLAnomalyProp> It(World); It; ++It)
	{
		if (ASLAnomalyProp* Prop = *It)
		{
			Prop->ResetAnomaly();
		}
	}

	for (TActorIterator<ASLMimicStalker> It(World); It; ++It)
	{
		if (ASLMimicStalker* Stalker = *It)
		{
			Stalker->ResetStalker(FVector(40.0f, 180.0f, 320.0f), FRotator(0.0f, -90.0f, 0.0f));
		}
	}

	if (USLPerceptionDirector* Director = World->GetSubsystem<USLPerceptionDirector>())
	{
		Director->ResetDirectorState();
	}

	SaveState.CurrentAct = 1;
	SaveState.EvidenceKeysFound = 0;
	SetPauseMenuOpen(false);
}
