#include "SLGameMode.h"
#include "SLHUD.h"
#include "SLPlayerCharacter.h"
#include "SLPlayerController.h"
#include "SLSaveSystem.h"
#include "SecondLook.h"

#include "Engine/World.h"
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
