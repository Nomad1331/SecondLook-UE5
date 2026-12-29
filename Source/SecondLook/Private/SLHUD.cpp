#include "SLHUD.h"
#include "SLDoorActor.h"
#include "SLDvrRecorder.h"
#include "SLGameMode.h"
#include "SLPlayerCharacter.h"
#include "SLBodycamCameraComponent.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

ASLHUD::ASLHUD()
{
}

FSLHudLayoutSnapshot ASLHUD::ComputeResponsiveLayout(float ViewW, float ViewH)
{
	FSLHudLayoutSnapshot Out;
	const float Scale = FMath::Clamp(FMath::Min(ViewW / 1920.0f, ViewH / 1080.0f), 0.55f, 1.8f);
	const float MarginX = FMath::Max(32.0f, ViewW * 0.035f);
	const float MarginY = FMath::Max(24.0f, ViewH * 0.035f);

	const float PromptW = 260.0f * Scale;
	const float PromptH = 40.0f * Scale;
	Out.PromptRect = FBox2D(
		FVector2D(ViewW * 0.5f - PromptW * 0.5f, ViewH - MarginY - PromptH),
		FVector2D(ViewW * 0.5f + PromptW * 0.5f, ViewH - MarginY));

	const float BadgeW = 190.0f * Scale;
	const float BadgeH = 40.0f * Scale;
	Out.RecBadgeRect = FBox2D(
		FVector2D(MarginX, MarginY),
		FVector2D(MarginX + BadgeW, MarginY + BadgeH));

	const float TimeW = 280.0f * Scale;
	const float TimeH = 40.0f * Scale;
	Out.TimecodeRect = FBox2D(
		FVector2D(ViewW - MarginX - TimeW, MarginY),
		FVector2D(ViewW - MarginX, MarginY + TimeH));

	// Centered DVR Playback Monitor (fits cleanly between top badges and bottom scrubber bar across 720p/1080p/2560x1080)
	const float MaxMonH = ViewH - (MarginY + TimeH + 16.0f * Scale) - (MarginY + 96.0f * Scale);
	const float MaxMonW = ViewW - MarginX * 2.0f;
	float MonH = FMath::Max(160.0f, FMath::Min(MaxMonH, MaxMonW * (9.0f / 16.0f)));
	float MonW = MonH * (16.0f / 9.0f);
	if (MonW > MaxMonW)
	{
		MonW = MaxMonW;
		MonH = MonW * (9.0f / 16.0f);
	}
	const float MonTop = MarginY + TimeH + 14.0f * Scale;
	Out.DvrMonitorRect = FBox2D(
		FVector2D(ViewW * 0.5f - MonW * 0.5f, MonTop),
		FVector2D(ViewW * 0.5f + MonW * 0.5f, MonTop + MonH));

	const float BarW = FMath::Min(MonW, ViewW - MarginX * 2.0f);
	const float BarH = 46.0f * Scale;
	const float BarTop = Out.DvrMonitorRect.Max.Y + 12.0f * Scale;
	Out.DvrScrubBarRect = FBox2D(
		FVector2D(ViewW * 0.5f - BarW * 0.5f, BarTop),
		FVector2D(ViewW * 0.5f + BarW * 0.5f, BarTop + BarH));

	const float PanelW = FMath::Min(540.0f * Scale, ViewW - MarginX * 2.0f);
	const float PanelH = FMath::Min(430.0f * Scale, ViewH - MarginY * 2.0f);
	const FVector2D PanelMin(ViewW * 0.5f - PanelW * 0.5f, ViewH * 0.5f - PanelH * 0.5f);
	const FVector2D PanelMax(ViewW * 0.5f + PanelW * 0.5f, ViewH * 0.5f + PanelH * 0.5f);
	Out.MenuPanelRect = FBox2D(PanelMin, PanelMax);

	struct FBtnDef { const TCHAR* Id; const TCHAR* Label; };
	static constexpr FBtnDef Defs[] = {
		{ TEXT("Resume"),      TEXT("RESUME INVESTIGATION") },
		{ TEXT("Sensitivity"), TEXT("LOOK SENSITIVITY  < 0.70 >") },
		{ TEXT("Gamma"),       TEXT("EXPOSURE GAMMA    < 0.00 >") },
		{ TEXT("HeadBob"),     TEXT("REDUCE HEAD-BOB   [OFF]") },
		{ TEXT("SaveQuit"),    TEXT("SAVE & EXIT") },
	};

	const float PadX = 28.0f * Scale;
	const float HeaderH = 68.0f * Scale;
	const float GapY = 12.0f * Scale;
	const int32 NumBtns = UE_ARRAY_COUNT(Defs);
	const float AvailH = (PanelH - HeaderH - 28.0f * Scale);
	const float BtnH = (AvailH - GapY * (NumBtns - 1)) / static_cast<float>(NumBtns);

	for (int32 i = 0; i < NumBtns; ++i)
	{
		FSLPauseButtonRect Btn;
		Btn.ActionId = Defs[i].Id;
		Btn.Label = Defs[i].Label;
		const float Top = PanelMin.Y + HeaderH + i * (BtnH + GapY);
		Btn.Rect = FBox2D(
			FVector2D(PanelMin.X + PadX, Top),
			FVector2D(PanelMax.X - PadX, Top + BtnH));
		Out.MenuButtons.Add(Btn);
	}
	return Out;
}

bool ASLHUD::ValidateLayoutNoOverlap(const FSLHudLayoutSnapshot& Layout, float ViewW, float ViewH, FString& OutError)
{
	auto CheckInBounds = [&](const FBox2D& R, const TCHAR* Name) -> bool {
		if (R.Min.X < 0.0f || R.Min.Y < 0.0f || R.Max.X > ViewW || R.Max.Y > ViewH || R.Min.X >= R.Max.X || R.Min.Y >= R.Max.Y)
		{
			OutError = FString::Printf(TEXT("%s rect out of viewport bounds %.0fx%.0f"), Name, ViewW, ViewH);
			return false;
		}
		return true;
	};

	if (!CheckInBounds(Layout.PromptRect, TEXT("PromptRect")) ||
		!CheckInBounds(Layout.RecBadgeRect, TEXT("RecBadgeRect")) ||
		!CheckInBounds(Layout.TimecodeRect, TEXT("TimecodeRect")) ||
		!CheckInBounds(Layout.DvrMonitorRect, TEXT("DvrMonitorRect")) ||
		!CheckInBounds(Layout.DvrScrubBarRect, TEXT("DvrScrubBarRect")) ||
		!CheckInBounds(Layout.MenuPanelRect, TEXT("MenuPanelRect")))
	{
		return false;
	}

	if (Layout.RecBadgeRect.Intersect(Layout.TimecodeRect))
	{
		OutError = TEXT("RecBadgeRect overlaps TimecodeRect");
		return false;
	}
	if (Layout.DvrMonitorRect.Intersect(Layout.DvrScrubBarRect) || Layout.DvrMonitorRect.Intersect(Layout.RecBadgeRect))
	{
		OutError = TEXT("DvrMonitorRect overlaps ScrubBar or RecBadge");
		return false;
	}

	for (int32 i = 0; i < Layout.MenuButtons.Num(); ++i)
	{
		if (!CheckInBounds(Layout.MenuButtons[i].Rect, *Layout.MenuButtons[i].ActionId))
		{
			return false;
		}
		for (int32 j = i + 1; j < Layout.MenuButtons.Num(); ++j)
		{
			if (Layout.MenuButtons[i].Rect.Intersect(Layout.MenuButtons[j].Rect))
			{
				OutError = FString::Printf(TEXT("Button %s overlaps %s"), *Layout.MenuButtons[i].ActionId, *Layout.MenuButtons[j].ActionId);
				return false;
			}
		}
	}
	return true;
}

void ASLHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const FSLHudLayoutSnapshot Layout = ComputeResponsiveLayout(W, H);

	ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	const ASLPlayerCharacter* Player = Cast<ASLPlayerCharacter>(GetOwningPawn());
	const bool bPaused = GM && GM->bPauseMenuOpen;
	const float CamAlpha = (Player && Player->BodycamCamera) ? Player->BodycamCamera->EvidenceCamAlpha : (Player && Player->bEvidenceCamRaised ? 1.0f : 0.0f);

	// 1. Minimalist Diegetic Prompt ONLY when gameplay unobstructed and aiming at interactive door
	if (!bPaused && Player)
	{
		if (const ASLDoorActor* Door = Player->FindFocusedDoor(240.0f))
		{
			const FBox2D& PR = Layout.PromptRect;
			DrawRect(FLinearColor(0.03f, 0.03f, 0.04f, 0.62f), PR.Min.X, PR.Min.Y, PR.GetSize().X, PR.GetSize().Y);
			DrawText(Door->GetInteractPrompt(), FLinearColor(0.92f, 0.92f, 0.90f, 0.95f), PR.Min.X + 20.0f, PR.Min.Y + 10.0f, GEngine->GetMediumFont(), 1.0f);
		}
	}

	// 2. Evidence Cam Viewfinder Chrome ONLY when Cam Raised (zero HUD clutter in natural Eye-View!)
	if (!bPaused && CamAlpha > 0.15f)
	{
		const float A = FMath::Clamp(CamAlpha, 0.0f, 1.0f);
		const FBox2D& R = Layout.RecBadgeRect;
		const FBox2D& T = Layout.TimecodeRect;
		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.55f * A), R.Min.X, R.Min.Y, R.GetSize().X, R.GetSize().Y);
		DrawText(TEXT("REC  [CAM_01]"), FLinearColor(0.95f, 0.20f, 0.18f, A), R.Min.X + 14.0f, R.Min.Y + 10.0f, GEngine->GetMediumFont(), 1.0f);

		const float SimSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		const int32 Secs = FMath::FloorToInt(SimSec) % 60;
		const int32 Mins = (FMath::FloorToInt(SimSec) / 60) % 60;
		const FString Stamp = FString::Printf(TEXT("2026-12-29 23:%02d:%02d"), Mins, Secs);
		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.55f * A), T.Min.X, T.Min.Y, T.GetSize().X, T.GetSize().Y);
		DrawText(Stamp, FLinearColor(0.90f, 0.92f, 0.90f, A), T.Min.X + 16.0f, T.Min.Y + 10.0f, GEngine->GetMediumFont(), 1.0f);

		// Subtle optical corner reticles
		const float Corner = 28.0f;
		const FLinearColor LineCol(0.85f, 0.88f, 0.85f, 0.55f * A);
		DrawLine(R.Min.X, R.Min.Y, R.Min.X + Corner, R.Min.Y, LineCol, 2.0f);
		DrawLine(R.Min.X, R.Min.Y, R.Min.X, R.Min.Y + Corner, LineCol, 2.0f);
		DrawLine(T.Max.X - Corner, T.Min.Y, T.Max.X, T.Min.Y, LineCol, 2.0f);
		DrawLine(T.Max.X, T.Min.Y, T.Max.X, T.Min.Y + Corner, LineCol, 2.0f);
	}

	// 2b. Rolling 12s Bodycam DVR Playback Bezel & Timeline Scrubber ([R] held)
	if (!bPaused && Player && Player->DvrRecorder && Player->DvrRecorder->bIsScrubbing)
	{
		DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, 0.78f), 0.0f, 0.0f, W, H);
		const FBox2D& Mon = Layout.DvrMonitorRect;
		const FBox2D& Bar = Layout.DvrScrubBarRect;

		// Outer chest-cam casing border
		DrawRect(FLinearColor(0.07f, 0.08f, 0.09f, 0.98f), Mon.Min.X - 6.0f, Mon.Min.Y - 6.0f, Mon.GetSize().X + 12.0f, Mon.GetSize().Y + 12.0f);
		if (UTextureRenderTarget2D* ScrubTex = Player->DvrRecorder->GetScrubbedFrameTexture())
		{
			DrawTexture(
				ScrubTex,
				Mon.Min.X, Mon.Min.Y, Mon.GetSize().X, Mon.GetSize().Y,
				0.0f, 0.0f, 1.0f, 1.0f,
				FLinearColor(0.86f, 0.96f, 0.90f, 1.0f),
				BLEND_Opaque);
		}
		else
		{
			DrawRect(FLinearColor(0.04f, 0.05f, 0.045f, 1.0f), Mon.Min.X, Mon.Min.Y, Mon.GetSize().X, Mon.GetSize().Y);
		}

		// Diegetic LCD header strip inside viewfinder
		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.72f), Mon.Min.X, Mon.Min.Y, Mon.GetSize().X, 34.0f);
		const FString DvrHeader = FString::Printf(
			TEXT("DVR PLAYBACK  //  %+.2fs   [SLOT %02d/%02d VALID]   (HOLD [R] + [A/D] OR WHEEL)"),
			Player->DvrRecorder->GetScrubTimeOffsetSeconds(),
			Player->DvrRecorder->GetScrubSlotIndex(),
			Player->DvrRecorder->ValidFrameCount);
		DrawText(DvrHeader, FLinearColor(0.95f, 0.62f, 0.20f, 1.0f), Mon.Min.X + 14.0f, Mon.Min.Y + 8.0f, GEngine->GetMediumFont(), 0.95f);

		// Bottom scrubber track & playhead
		DrawRect(FLinearColor(0.05f, 0.06f, 0.07f, 0.94f), Bar.Min.X, Bar.Min.Y, Bar.GetSize().X, Bar.GetSize().Y);
		const int32 Cap = USLDvrRecorder::RingCapacity;
		const float PadTrack = 16.0f;
		const float TrackW = FMath::Max(40.0f, Bar.GetSize().X - PadTrack * 2.0f);
		const float TrackY = Bar.Min.Y + Bar.GetSize().Y * 0.5f;
		DrawLine(Bar.Min.X + PadTrack, TrackY, Bar.Max.X - PadTrack, TrackY, FLinearColor(0.32f, 0.36f, 0.40f, 0.9f), 2.0f);

		const float NormPos = 1.0f - (static_cast<float>(Player->DvrRecorder->ScrubAgeSlots) / static_cast<float>(FMath::Max(1, Cap - 1)));
		const float CursorX = Bar.Min.X + PadTrack + FMath::Clamp(NormPos, 0.0f, 1.0f) * TrackW;
		DrawRect(FLinearColor(0.95f, 0.24f, 0.18f, 1.0f), CursorX - 5.0f, Bar.Min.Y + 6.0f, 10.0f, Bar.GetSize().Y - 12.0f);
	}

	// 3. Accessible Pause & Calibration Menu
	if (bPaused && GM)
	{
		DrawRect(FLinearColor(0.0f, 0.0f, 0.01f, 0.68f), 0.0f, 0.0f, W, H);
		const FBox2D& MP = Layout.MenuPanelRect;
		DrawRect(FLinearColor(0.07f, 0.08f, 0.10f, 0.94f), MP.Min.X, MP.Min.Y, MP.GetSize().X, MP.GetSize().Y);
		DrawText(TEXT("SECOND LOOK // PAUSE"), FLinearColor(0.94f, 0.92f, 0.88f, 1.0f), MP.Min.X + 28.0f, MP.Min.Y + 20.0f, GEngine->GetLargeFont(), 1.15f);

		for (int32 i = 0; i < Layout.MenuButtons.Num(); ++i)
		{
			const FSLPauseButtonRect& Btn = Layout.MenuButtons[i];
			const bool bFocused = (i == FocusedMenuIndex);
			const FLinearColor FillCol = bFocused ? FLinearColor(0.22f, 0.28f, 0.36f, 0.95f) : FLinearColor(0.11f, 0.13f, 0.16f, 0.88f);
			DrawRect(FillCol, Btn.Rect.Min.X, Btn.Rect.Min.Y, Btn.Rect.GetSize().X, Btn.Rect.GetSize().Y);

			FString DynamicLabel = Btn.Label;
			if (Btn.ActionId == TEXT("Sensitivity"))
			{
				DynamicLabel = FString::Printf(TEXT("LOOK SENSITIVITY  < %.2f >"), GM->SaveState.Settings.MouseSensitivity);
			}
			else if (Btn.ActionId == TEXT("Gamma"))
			{
				DynamicLabel = FString::Printf(TEXT("EXPOSURE GAMMA    < %+0.2f >"), GM->SaveState.Settings.GammaOffset);
			}
			else if (Btn.ActionId == TEXT("HeadBob"))
			{
				DynamicLabel = FString::Printf(TEXT("REDUCE HEAD-BOB   [%s]"), GM->SaveState.Settings.bReduceHeadBob ? TEXT("ON") : TEXT("OFF"));
			}
			DrawText(DynamicLabel, bFocused ? FLinearColor(1.0f, 0.96f, 0.86f, 1.0f) : FLinearColor(0.78f, 0.80f, 0.82f, 1.0f),
				Btn.Rect.Min.X + 18.0f, Btn.Rect.Min.Y + 12.0f, GEngine->GetMediumFont(), 1.0f);
		}
	}
}

void ASLHUD::NavigateMenuUp()
{
	FocusedMenuIndex = (FocusedMenuIndex + 4) % 5;
}

void ASLHUD::NavigateMenuDown()
{
	FocusedMenuIndex = (FocusedMenuIndex + 1) % 5;
}

void ASLHUD::AdjustFocusedMenu(float DirectionSign)
{
	ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	if (!GM || !GM->bPauseMenuOpen) return;

	if (FocusedMenuIndex == 1)
	{
		GM->SaveState.Settings.MouseSensitivity = FMath::Clamp(GM->SaveState.Settings.MouseSensitivity + DirectionSign * 0.10f, 0.25f, 1.80f);
		GM->SaveCurrentState();
	}
	else if (FocusedMenuIndex == 2)
	{
		GM->SaveState.Settings.GammaOffset = FMath::Clamp(GM->SaveState.Settings.GammaOffset + DirectionSign * 0.10f, -1.0f, 1.0f);
		GM->SaveCurrentState();
	}
	else if (FocusedMenuIndex == 3)
	{
		GM->SaveState.Settings.bReduceHeadBob = !GM->SaveState.Settings.bReduceHeadBob;
		GM->SaveCurrentState();
	}
}

bool ASLHUD::ActivateFocusedMenuItem()
{
	ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	if (!GM || !GM->bPauseMenuOpen) return false;

	if (FocusedMenuIndex == 0)
	{
		GM->SetPauseMenuOpen(false);
		return true;
	}
	if (FocusedMenuIndex >= 1 && FocusedMenuIndex <= 3)
	{
		AdjustFocusedMenu(1.0f);
		return true;
	}
	if (FocusedMenuIndex == 4)
	{
		GM->SaveCurrentState();
		if (APlayerController* PC = GetOwningPlayerController())
		{
			UKismetSystemLibrary::QuitGame(GetWorld(), PC, EQuitPreference::Quit, false);
		}
		return true;
	}
	return false;
}

bool ASLHUD::HandleMenuClick(const FVector2D& ScreenPos, const FVector2D& OverrideViewSize)
{
	FVector2D ViewSize = OverrideViewSize;
	if (ViewSize.X <= 0.0f || ViewSize.Y <= 0.0f)
	{
		ViewSize = GetEffectiveViewportSize();
	}
	if (ViewSize.X <= 0.0f || ViewSize.Y <= 0.0f) return false;

	const FSLHudLayoutSnapshot Layout = ComputeResponsiveLayout(ViewSize.X, ViewSize.Y);
	for (int32 i = 0; i < Layout.MenuButtons.Num(); ++i)
	{
		if (Layout.MenuButtons[i].Rect.IsInside(ScreenPos))
		{
			FocusedMenuIndex = i;
			if (i == 1 || i == 2)
			{
				const float MidX = Layout.MenuButtons[i].Rect.GetCenter().X;
				AdjustFocusedMenu(ScreenPos.X < MidX ? -1.0f : 1.0f);
				return true;
			}
			return ActivateFocusedMenuItem();
		}
	}
	return false;
}

FVector2D ASLHUD::GetEffectiveViewportSize() const
{
	if (Canvas && Canvas->SizeX > 0.0f && Canvas->SizeY > 0.0f)
	{
		return FVector2D(Canvas->SizeX, Canvas->SizeY);
	}
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D Sz = FVector2D::ZeroVector;
		GEngine->GameViewport->GetViewportSize(Sz);
		if (Sz.X > 0.0f && Sz.Y > 0.0f)
		{
			return Sz;
		}
	}
	return FVector2D(1920.0f, 1080.0f);
}
