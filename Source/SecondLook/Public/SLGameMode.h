#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SLTypes.h"
#include "SLGameMode.generated.h"

UCLASS()
class SECONDLOOK_API ASLGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASLGameMode();
	virtual void BeginPlay() override;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|State")
	FSLSaveState SaveState;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|UI")
	bool bPauseMenuOpen = false;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Save")
	bool SaveCurrentState();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|UI")
	void SetPauseMenuOpen(bool bOpen);

	/** Resets dynamic world anomalies, DVR ring, and stalker state cleanly on Retry without residual frame leakage. */
	UFUNCTION(BlueprintCallable, Category = "SecondLook|Run")
	void ResetRunForRetry();
};
