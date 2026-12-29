#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SLHUD.generated.h"

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLPauseButtonRect
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FString ActionId;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FString Label;

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D Rect = FBox2D(ForceInit);
};

USTRUCT(BlueprintType)
struct SECONDLOOK_API FSLHudLayoutSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D PromptRect = FBox2D(ForceInit);

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D RecBadgeRect = FBox2D(ForceInit);

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D TimecodeRect = FBox2D(ForceInit);

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D DvrMonitorRect = FBox2D(ForceInit);

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D DvrScrubBarRect = FBox2D(ForceInit);

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D NoteCardRect = FBox2D(ForceInit);

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D ObjectiveRect = FBox2D(ForceInit);

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	FBox2D MenuPanelRect = FBox2D(ForceInit);

	UPROPERTY(BlueprintReadOnly, Category = "SecondLook|UI")
	TArray<FSLPauseButtonRect> MenuButtons;
};

/**
 * Diegetic HUD (minimalist prompt + on-demand Evidence Cam REC frame) and DPI-anchored Pause/Settings menu.
 */
UCLASS()
class SECONDLOOK_API ASLHUD : public AHUD
{
	GENERATED_BODY()

public:
	ASLHUD();

	virtual void DrawHUD() override;

	UPROPERTY(BlueprintReadWrite, Category = "SecondLook|UI")
	int32 FocusedMenuIndex = 0;

	static FSLHudLayoutSnapshot ComputeResponsiveLayout(float ViewW, float ViewH);
	static FSLHudLayoutSnapshot ComputeMenuVariantLayout(float ViewW, float ViewH, int32 ButtonCount, const TArray<FString>& ActionIds, const TArray<FString>& Labels);
	static bool ValidateLayoutNoOverlap(const FSLHudLayoutSnapshot& Layout, float ViewW, float ViewH, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|UI")
	void NavigateMenuUp();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|UI")
	void NavigateMenuDown();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|UI")
	void AdjustFocusedMenu(float DirectionSign);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|UI")
	bool ActivateFocusedMenuItem();

	UFUNCTION(BlueprintCallable, Category = "SecondLook|UI")
	bool HandleMenuClick(const FVector2D& ScreenPos, const FVector2D& OverrideViewSize = FVector2D::ZeroVector);

	FVector2D GetEffectiveViewportSize() const;
	bool IsCanvasActive() const { return Canvas != nullptr; }
};
