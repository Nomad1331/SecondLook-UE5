#include "SLPlayerController.h"
#include "SLGameMode.h"
#include "SLHUD.h"

#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

ASLPlayerController::ASLPlayerController()
{
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void ASLPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (!InputComponent) return;

	InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &ASLPlayerController::OnMenuUp);
	InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &ASLPlayerController::OnMenuDown);
	InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ASLPlayerController::OnMenuLeft);
	InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ASLPlayerController::OnMenuRight);
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASLPlayerController::OnMenuConfirm);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ASLPlayerController::OnMenuMouseClick);
}

void ASLPlayerController::OnMenuUp()
{
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (GM->IsMenuOverlayActive())
		{
			if (ASLHUD* HUD = Cast<ASLHUD>(GetHUD())) HUD->NavigateMenuUp();
		}
	}
}

void ASLPlayerController::OnMenuDown()
{
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (GM->IsMenuOverlayActive())
		{
			if (ASLHUD* HUD = Cast<ASLHUD>(GetHUD())) HUD->NavigateMenuDown();
		}
	}
}

void ASLPlayerController::OnMenuLeft()
{
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (GM->IsMenuOverlayActive())
		{
			if (ASLHUD* HUD = Cast<ASLHUD>(GetHUD())) HUD->AdjustFocusedMenu(-1.0f);
		}
	}
}

void ASLPlayerController::OnMenuRight()
{
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (GM->IsMenuOverlayActive())
		{
			if (ASLHUD* HUD = Cast<ASLHUD>(GetHUD())) HUD->AdjustFocusedMenu(1.0f);
		}
	}
}

void ASLPlayerController::OnMenuConfirm()
{
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (GM->IsMenuOverlayActive())
		{
			if (ASLHUD* HUD = Cast<ASLHUD>(GetHUD())) HUD->ActivateFocusedMenuItem();
		}
	}
}

void ASLPlayerController::OnMenuMouseClick()
{
	if (const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld())))
	{
		if (GM->IsMenuOverlayActive())
		{
			float MX = 0.0f, MY = 0.0f;
			if (GetMousePosition(MX, MY))
			{
				if (ASLHUD* HUD = Cast<ASLHUD>(GetHUD()))
				{
					HUD->HandleMenuClick(FVector2D(MX, MY));
				}
			}
		}
	}
}
