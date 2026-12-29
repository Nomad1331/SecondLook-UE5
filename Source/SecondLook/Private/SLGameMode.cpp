#include "SLGameMode.h"
#include "SLAnomalyProp.h"
#include "SLDvrRecorder.h"
#include "SLEvidenceActor.h"
#include "SLHUD.h"
#include "SLInvestigationDirector.h"
#include "SLMimicStalker.h"
#include "SLPerceptionDirector.h"
#include "SLPlayerCharacter.h"
#include "SLPlayerController.h"
#include "SLSaveSystem.h"
#include "SecondLook.h"

#include "Components/SpotLightComponent.h"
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
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(GetWorld(), true);
	bIsMainMenu = LevelName.Contains(TEXT("MainMenu"));
	bShowControlsOverlay = false;

	if (bIsMainMenu)
	{
		bPauseMenuOpen = false;
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
		{
			PC->bShowMouseCursor = true;
			PC->SetInputMode(FInputModeGameAndUI());
		}
	}
	else
	{
		if (USLInvestigationDirector* Campaign = GetWorld() ? GetWorld()->GetSubsystem<USLInvestigationDirector>() : nullptr)
		{
			if (SaveState.bResumeSavedRun && HasSavedProgress())
			{
				Campaign->RestoreFromSaveState(SaveState);
			}
			else
			{
				Campaign->ResetCampaign(SaveState.RunSeed);
			}
		}
		SetPauseMenuOpen(false);
	}
}

bool ASLGameMode::IsMenuOverlayActive() const
{
	if (bIsMainMenu || bPauseMenuOpen)
	{
		return true;
	}
	if (const UWorld* W = GetWorld())
	{
		if (const USLInvestigationDirector* Campaign = W->GetSubsystem<USLInvestigationDirector>())
		{
			return Campaign->ActiveEnding != ESLGameEnding::None;
		}
	}
	return false;
}

bool ASLGameMode::HasSavedProgress() const
{
	return SaveState.bResumeSavedRun && (SaveState.CurrentAct > 1 || SaveState.EvidenceKeysFound > 0 || SaveState.CollectedEvidenceIds.Num() > 0);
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
			Player->bHasUsedSensorThisRun = false;
			Player->StopSprint();
			if (Player->bIsCrouchedStealth)
			{
				Player->UnCrouch();
				Player->bIsCrouchedStealth = false;
			}
			Player->bFlashlightOn = !bIsMainMenu;
			if (Player->Flashlight)
			{
				Player->Flashlight->SetVisibility(Player->bFlashlightOn);
			}
			Player->SetActorLocation(FVector(-430.0f, -390.0f, 95.0f), false, nullptr, ETeleportType::TeleportPhysics);
			if (AController* PC = Player->GetController())
			{
				PC->SetControlRotation(FRotator(0.0f, 38.0f, 0.0f));
			}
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
			Stalker->ResetStalker(USLInvestigationDirector::GetRoomAmbushSpawn(TEXT("HallwayB")), FRotator(0.0f, -90.0f, 0.0f));
		}
	}

	for (TActorIterator<ASLEvidenceActor> It(World); It; ++It)
	{
		if (ASLEvidenceActor* Ev = *It)
		{
			Ev->ResetEvidence();
		}
	}

	if (USLPerceptionDirector* Director = World->GetSubsystem<USLPerceptionDirector>())
	{
		Director->ResetDirectorState();
	}
	if (USLInvestigationDirector* Campaign = World->GetSubsystem<USLInvestigationDirector>())
	{
		Campaign->ResetCampaign(SaveState.RunSeed);
	}

	bShowControlsOverlay = false;
	SaveState.CurrentAct = 1;
	SaveState.EvidenceKeysFound = 0;
	SaveState.SecretCluesFound = 0;
	SaveState.CollectedEvidenceIds.Reset();
	SaveState.bLockdownDisarmed = false;
	SaveState.bResumeSavedRun = false;
	SaveCurrentState();
	SetPauseMenuOpen(false);
}
