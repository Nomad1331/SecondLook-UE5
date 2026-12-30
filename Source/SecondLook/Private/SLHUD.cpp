#include "SLHUD.h"
#include "SLBodycamCameraComponent.h"
#include "SLDoorActor.h"
#include "SLDvrRecorder.h"
#include "SLEvidenceActor.h"
#include "SLGameMode.h"
#include "SLInvestigationDirector.h"
#include "SLPlayerCharacter.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	void BuildMenuDescriptor(
		const ASLGameMode* GM,
		const USLInvestigationDirector* Campaign,
		FString& OutTitle,
		FString& OutSubtitle,
		TArray<FString>& OutActionIds,
		TArray<FString>& OutLabels)
	{
		OutActionIds.Reset();
		OutLabels.Reset();
		if (!GM) return;

		if (GM->bIsMainMenu)
		{
			if (GM->bShowControlsOverlay)
			{
				OutTitle = TEXT("SECOND LOOK // CONTROLS & BRIEF");
				OutSubtitle = TEXT("WASD Move | Shift Sprint | C Crouch | F Light | E Inspect\nHold [RMB] Evidence Cam  |  Hold [R] + A/D/Wheel DVR");
				OutActionIds.Add(TEXT("CloseControls"));
				OutLabels.Add(TEXT("BACK TO MAIN MENU"));
				return;
			}

			OutTitle = TEXT("SECOND LOOK");
			OutSubtitle = FString::Printf(TEXT("BODYCAM HORROR  |  SEED %d  |  RUNS: %d"),
				GM->SaveState.RunSeed, GM->SaveState.RunsCompleted);
			OutActionIds.Add(TEXT("NewInvestigation"));
			OutLabels.Add(TEXT("NEW INVESTIGATION"));
			if (GM->HasSavedProgress())
			{
				OutActionIds.Add(TEXT("ContinueInvestigation"));
				OutLabels.Add(FString::Printf(TEXT("CONTINUE  [ACT %d | SEED %d]"),
					GM->SaveState.CurrentAct, GM->SaveState.RunSeed));
			}
			OutActionIds.Add(TEXT("Controls"));
			OutLabels.Add(TEXT("CONTROLS & BRIEF"));
			OutActionIds.Add(TEXT("QuitGame"));
			OutLabels.Add(TEXT("QUIT TO DESKTOP"));
			return;
		}

		if (Campaign && Campaign->ActiveEnding != ESLGameEnding::None)
		{
			switch (Campaign->ActiveEnding)
			{
			case ESLGameEnding::UncannyDoubt_Secret:
				OutTitle = TEXT("ENDING II // UNCANNY DOUBT [SECRET]");
				OutSubtitle = TEXT("Bulkhead breached with the hidden reel proving your bodycam feed was altered.");
				break;
			case ESLGameEnding::Truth_Escaped:
				OutTitle = TEXT("ENDING I // TRUTH ESCAPED");
				OutSubtitle = TEXT("You ignored the mimicked front door and breached the true basement bulkhead.");
				break;
			case ESLGameEnding::Deceived_Loop:
				OutTitle = TEXT("ENDING III // DECEIVED LOOP");
				OutSubtitle = TEXT("The unlocked front foyer door belonged to the house. Seek the basement exit.");
				break;
			default:
				OutTitle = TEXT("ASSIMILATED // SIGNAL LOST");
				OutSubtitle = TEXT("The mimic closed distance while unobserved. Hold direct light and clear sightlines.");
				break;
			}
			OutActionIds.Add(TEXT("RetryRun"));
			OutLabels.Add(TEXT("RETRY INVESTIGATION"));
			OutActionIds.Add(TEXT("ReturnMainMenu"));
			OutLabels.Add(TEXT("MAIN MENU"));
			return;
		}

		OutTitle = TEXT("SECOND LOOK // PAUSE");
		OutSubtitle = Campaign ? Campaign->GetCurrentObjectiveHint() : TEXT("INVESTIGATION SUSPENDED");
		OutActionIds = { TEXT("Resume"), TEXT("Sensitivity"), TEXT("Gamma"), TEXT("HeadBob"), TEXT("InvertY"), TEXT("SaveQuit") };
		OutLabels = {
			TEXT("RESUME INVESTIGATION"),
			FString::Printf(TEXT("LOOK SENSITIVITY  < %.2f >"), GM->SaveState.Settings.MouseSensitivity),
			FString::Printf(TEXT("EXPOSURE GAMMA    < %+0.2f >"), GM->SaveState.Settings.GammaOffset),
			FString::Printf(TEXT("REDUCE HEAD-BOB   [%s]"), GM->SaveState.Settings.bReduceHeadBob ? TEXT("ON") : TEXT("OFF")),
			FString::Printf(TEXT("INVERT LOOK Y     [%s]"), GM->SaveState.Settings.bInvertLookY ? TEXT("ON") : TEXT("OFF")),
			TEXT("SAVE & MAIN MENU")
		};
	}
}

ASLHUD::ASLHUD()
{
}

FSLHudLayoutSnapshot ASLHUD::ComputeResponsiveLayout(float ViewW, float ViewH)
{
	const TArray<FString> DefaultIds = {
		TEXT("Resume"), TEXT("Sensitivity"), TEXT("Gamma"), TEXT("HeadBob"), TEXT("InvertY"), TEXT("SaveQuit")
	};
	const TArray<FString> DefaultLabels = {
		TEXT("RESUME INVESTIGATION"),
		TEXT("LOOK SENSITIVITY  < 0.70 >"),
		TEXT("EXPOSURE GAMMA    < 0.00 >"),
		TEXT("REDUCE HEAD-BOB   [OFF]"),
		TEXT("INVERT LOOK Y     [OFF]"),
		TEXT("SAVE & MAIN MENU")
	};
	return ComputeMenuVariantLayout(ViewW, ViewH, DefaultIds.Num(), DefaultIds, DefaultLabels);
}

FSLHudLayoutSnapshot ASLHUD::ComputeMenuVariantLayout(
	float ViewW,
	float ViewH,
	int32 ButtonCount,
	const TArray<FString>& ActionIds,
	const TArray<FString>& Labels)
{
	FSLHudLayoutSnapshot Out;
	const float Scale = FMath::Clamp(FMath::Min(ViewW / 1920.0f, ViewH / 1080.0f), 0.55f, 1.8f);
	const float MarginX = FMath::Max(32.0f, ViewW * 0.035f);
	const float MarginY = FMath::Max(24.0f, ViewH * 0.035f);

	const float PromptW = 280.0f * Scale;
	const float PromptH = 40.0f * Scale;
	Out.PromptRect = FBox2D(
		FVector2D(ViewW * 0.5f - PromptW * 0.5f, ViewH - MarginY - PromptH),
		FVector2D(ViewW * 0.5f + PromptW * 0.5f, ViewH - MarginY));

	const float NoteW = FMath::Min(680.0f * Scale, ViewW - MarginX * 2.0f);
	const float NoteH = 84.0f * Scale;
	const float NoteBottom = Out.PromptRect.Min.Y - 10.0f * Scale;
	Out.NoteCardRect = FBox2D(
		FVector2D(ViewW * 0.5f - NoteW * 0.5f, NoteBottom - NoteH),
		FVector2D(ViewW * 0.5f + NoteW * 0.5f, NoteBottom));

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

	const float AvailObjW = FMath::Max(160.0f, (Out.TimecodeRect.Min.X - Out.RecBadgeRect.Max.X) - 20.0f * Scale);
	const float ObjW = FMath::Min(720.0f * Scale, AvailObjW);
	const float ObjH = 36.0f * Scale;
	Out.ObjectiveRect = FBox2D(
		FVector2D(ViewW * 0.5f - ObjW * 0.5f, MarginY),
		FVector2D(ViewW * 0.5f + ObjW * 0.5f, MarginY + ObjH));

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

	const int32 SafeBtns = FMath::Max(1, ButtonCount);
	const float PanelW = FMath::Min(FMath::Max(640.0f * Scale, 580.0f), ViewW - MarginX * 2.0f);
	const float DesiredH = (156.0f + SafeBtns * 58.0f) * Scale;
	const float PanelH = FMath::Min(DesiredH, ViewH - MarginY * 2.0f);
	const FVector2D PanelMin(ViewW * 0.5f - PanelW * 0.5f, ViewH * 0.5f - PanelH * 0.5f);
	const FVector2D PanelMax(ViewW * 0.5f + PanelW * 0.5f, ViewH * 0.5f + PanelH * 0.5f);
	Out.MenuPanelRect = FBox2D(PanelMin, PanelMax);

	const float PadX = 28.0f * Scale;
	const float HeaderH = 104.0f * Scale;
	const float GapY = 12.0f * Scale;
	const float AvailH = FMath::Max(44.0f, PanelH - HeaderH - 26.0f * Scale);
	const float BtnH = FMath::Max(26.0f * Scale, (AvailH - GapY * (SafeBtns - 1)) / static_cast<float>(SafeBtns));

	for (int32 i = 0; i < SafeBtns; ++i)
	{
		FSLPauseButtonRect Btn;
		Btn.ActionId = ActionIds.IsValidIndex(i) ? ActionIds[i] : FString::Printf(TEXT("Action_%d"), i);
		Btn.Label = Labels.IsValidIndex(i) ? Labels[i] : Btn.ActionId;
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
		!CheckInBounds(Layout.NoteCardRect, TEXT("NoteCardRect")) ||
		!CheckInBounds(Layout.ObjectiveRect, TEXT("ObjectiveRect")) ||
		!CheckInBounds(Layout.RecBadgeRect, TEXT("RecBadgeRect")) ||
		!CheckInBounds(Layout.TimecodeRect, TEXT("TimecodeRect")) ||
		!CheckInBounds(Layout.DvrMonitorRect, TEXT("DvrMonitorRect")) ||
		!CheckInBounds(Layout.DvrScrubBarRect, TEXT("DvrScrubBarRect")) ||
		!CheckInBounds(Layout.MenuPanelRect, TEXT("MenuPanelRect")))
	{
		return false;
	}

	if (Layout.RecBadgeRect.Intersect(Layout.TimecodeRect) ||
		Layout.RecBadgeRect.Intersect(Layout.ObjectiveRect) ||
		Layout.TimecodeRect.Intersect(Layout.ObjectiveRect))
	{
		OutError = TEXT("Top strip rects (RecBadge / Objective / Timecode) overlap");
		return false;
	}
	if (Layout.PromptRect.Intersect(Layout.NoteCardRect) ||
		Layout.NoteCardRect.Intersect(Layout.ObjectiveRect))
	{
		OutError = TEXT("NoteCardRect overlaps PromptRect or ObjectiveRect");
		return false;
	}
	if (Layout.DvrMonitorRect.Intersect(Layout.DvrScrubBarRect) ||
		Layout.DvrMonitorRect.Intersect(Layout.RecBadgeRect) ||
		Layout.DvrMonitorRect.Intersect(Layout.ObjectiveRect))
	{
		OutError = TEXT("DvrMonitorRect overlaps ScrubBar, RecBadge, or ObjectiveRect");
		return false;
	}

	for (int32 i = 0; i < Layout.MenuButtons.Num(); ++i)
	{
		if (!CheckInBounds(Layout.MenuButtons[i].Rect, *Layout.MenuButtons[i].ActionId))
		{
			return false;
		}
		if (!Layout.MenuPanelRect.IsInside(Layout.MenuButtons[i].Rect.Min) || !Layout.MenuPanelRect.IsInside(Layout.MenuButtons[i].Rect.Max))
		{
			OutError = FString::Printf(TEXT("Button %s spills outside MenuPanelRect"), *Layout.MenuButtons[i].ActionId);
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
	USLInvestigationDirector* Campaign = GetWorld() ? GetWorld()->GetSubsystem<USLInvestigationDirector>() : nullptr;
	const ASLPlayerCharacter* Player = Cast<ASLPlayerCharacter>(GetOwningPawn());
	const bool bMenuOverlay = GM && GM->IsMenuOverlayActive();
	const bool bScrubbing = Player && Player->DvrRecorder && Player->DvrRecorder->bIsScrubbing;
	const float CamAlpha = (Player && Player->BodycamCamera) ? Player->BodycamCamera->EvidenceCamAlpha : (Player && Player->bEvidenceCamRaised ? 1.0f : 0.0f);

	// 1. Live Investigation HUD (minimalist prompt + faint top objective header + timed clue notes)
	if (!bMenuOverlay && Player)
	{
		if (Campaign && !bScrubbing)
		{
			const FBox2D& OR = Layout.ObjectiveRect;
			DrawRect(FLinearColor(0.02f, 0.025f, 0.03f, 0.56f), OR.Min.X, OR.Min.Y, OR.GetSize().X, OR.GetSize().Y);
			DrawText(Campaign->GetCurrentObjectiveHint(), FLinearColor(0.84f, 0.87f, 0.82f, 0.92f),
				OR.Min.X + 14.0f, OR.Min.Y + 9.0f, GEngine->GetSmallFont(), 1.0f);

			if (Campaign->NoteDisplayTimerSec > 0.0f && !Campaign->ActiveNoteBody.IsEmpty())
			{
				const FBox2D& NR = Layout.NoteCardRect;
				DrawRect(FLinearColor(0.03f, 0.035f, 0.04f, 0.86f), NR.Min.X, NR.Min.Y, NR.GetSize().X, NR.GetSize().Y);
				DrawText(Campaign->ActiveNoteTitle, FLinearColor(0.95f, 0.68f, 0.24f, 0.98f),
					NR.Min.X + 16.0f, NR.Min.Y + 10.0f, GEngine->GetMediumFont(), 0.95f);
				DrawText(Campaign->ActiveNoteBody, FLinearColor(0.90f, 0.90f, 0.88f, 0.95f),
					NR.Min.X + 16.0f, NR.Min.Y + 34.0f, GEngine->GetSmallFont(), 1.0f);
			}
		}

		FString PromptText;
		if (const ASLEvidenceActor* Evidence = Player->FindFocusedEvidence(240.0f))
		{
			PromptText = Evidence->GetInteractPrompt();
		}
		else if (const ASLDoorActor* Door = Player->FindFocusedDoor(240.0f))
		{
			PromptText = Door->GetInteractPrompt();
		}

		if (!PromptText.IsEmpty() && !bScrubbing)
		{
			const FBox2D& PR = Layout.PromptRect;
			DrawRect(FLinearColor(0.03f, 0.03f, 0.04f, 0.68f), PR.Min.X, PR.Min.Y, PR.GetSize().X, PR.GetSize().Y);
			DrawText(PromptText, FLinearColor(0.92f, 0.92f, 0.90f, 0.96f), PR.Min.X + 16.0f, PR.Min.Y + 10.0f, GEngine->GetMediumFont(), 0.95f);
		}
	}

	// 2. Evidence Cam Viewfinder Chrome ONLY when Cam Raised
	if (!bMenuOverlay && CamAlpha > 0.15f)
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

		const float Corner = 28.0f;
		const FLinearColor LineCol(0.85f, 0.88f, 0.85f, 0.55f * A);
		DrawLine(R.Min.X, R.Min.Y, R.Min.X + Corner, R.Min.Y, LineCol, 2.0f);
		DrawLine(R.Min.X, R.Min.Y, R.Min.X, R.Min.Y + Corner, LineCol, 2.0f);
		DrawLine(T.Max.X - Corner, T.Min.Y, T.Max.X, T.Min.Y, LineCol, 2.0f);
		DrawLine(T.Max.X, T.Min.Y, T.Max.X, T.Min.Y + Corner, LineCol, 2.0f);
	}

	// 2b. Rolling 12s Bodycam DVR Playback Bezel & Timeline Scrubber ([R] held)
	if (!bMenuOverlay && bScrubbing)
	{
		DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, 0.78f), 0.0f, 0.0f, W, H);
		const FBox2D& Mon = Layout.DvrMonitorRect;
		const FBox2D& Bar = Layout.DvrScrubBarRect;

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

		DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.72f), Mon.Min.X, Mon.Min.Y, Mon.GetSize().X, 34.0f);
		const FString DvrHeader = FString::Printf(
			TEXT("DVR PLAYBACK  //  %+.2fs   [SLOT %02d/%02d VALID]   (HOLD [R] + [A/D] OR WHEEL)"),
			Player->DvrRecorder->GetScrubTimeOffsetSeconds(),
			Player->DvrRecorder->GetScrubSlotIndex(),
			Player->DvrRecorder->ValidFrameCount);
		DrawText(DvrHeader, FLinearColor(0.95f, 0.62f, 0.20f, 1.0f), Mon.Min.X + 14.0f, Mon.Min.Y + 8.0f, GEngine->GetMediumFont(), 0.95f);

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

	// 3. Unified Main Menu / Ending Card / Accessible Pause Menu
	if (bMenuOverlay && GM)
	{
		FString Title, Subtitle;
		TArray<FString> Ids, Labels;
		BuildMenuDescriptor(GM, Campaign, Title, Subtitle, Ids, Labels);
		const FSLHudLayoutSnapshot MenuLayout = ComputeMenuVariantLayout(W, H, Ids.Num(), Ids, Labels);
		const int32 SafeFocus = (Ids.Num() > 0) ? ((FocusedMenuIndex % Ids.Num() + Ids.Num()) % Ids.Num()) : 0;

		const float Scale = FMath::Clamp(FMath::Min(W / 1920.0f, H / 1080.0f), 0.55f, 1.8f);
		DrawRect(FLinearColor(0.0f, 0.0f, 0.01f, GM->bIsMainMenu ? 0.16f : 0.74f), 0.0f, 0.0f, W, H);
		const FBox2D& MP = MenuLayout.MenuPanelRect;
		DrawRect(FLinearColor(0.04f, 0.05f, 0.06f, GM->bIsMainMenu ? 0.44f : 0.94f), MP.Min.X, MP.Min.Y, MP.GetSize().X, MP.GetSize().Y);
		DrawText(Title, FLinearColor(0.96f, 0.94f, 0.90f, 1.0f), MP.Min.X + 26.0f * Scale, MP.Min.Y + 16.0f * Scale, GEngine->GetLargeFont(), 1.1f * FMath::Clamp(Scale, 0.75f, 1.25f));
		TArray<FString> SubLines;
		Subtitle.ParseIntoArrayLines(SubLines);
		for (int32 LineIdx = 0; LineIdx < SubLines.Num(); ++LineIdx)
		{
			DrawText(SubLines[LineIdx], FLinearColor(0.76f, 0.78f, 0.74f, 0.94f), MP.Min.X + 26.0f * Scale, MP.Min.Y + (48.0f + LineIdx * 18.0f) * Scale, GEngine->GetSmallFont(), 1.0f);
		}

		for (int32 i = 0; i < MenuLayout.MenuButtons.Num(); ++i)
		{
			const FSLPauseButtonRect& Btn = MenuLayout.MenuButtons[i];
			const bool bFocused = (i == SafeFocus);
			const FLinearColor FillCol = bFocused ? FLinearColor(0.22f, 0.28f, 0.36f, 0.96f) : FLinearColor(0.11f, 0.13f, 0.16f, 0.90f);
			DrawRect(FillCol, Btn.Rect.Min.X, Btn.Rect.Min.Y, Btn.Rect.GetSize().X, Btn.Rect.GetSize().Y);
			DrawText(Btn.Label, bFocused ? FLinearColor(1.0f, 0.96f, 0.86f, 1.0f) : FLinearColor(0.80f, 0.82f, 0.84f, 1.0f),
				Btn.Rect.Min.X + 18.0f * Scale, Btn.Rect.Min.Y + 11.0f * Scale, GEngine->GetMediumFont(), 0.95f * FMath::Clamp(Scale, 0.75f, 1.25f));
		}
	}
}

void ASLHUD::NavigateMenuUp()
{
	const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	const USLInvestigationDirector* Campaign = GetWorld() ? GetWorld()->GetSubsystem<USLInvestigationDirector>() : nullptr;
	FString T, S; TArray<FString> Ids, Labels;
	BuildMenuDescriptor(GM, Campaign, T, S, Ids, Labels);
	const int32 Count = FMath::Max(1, Ids.Num());
	FocusedMenuIndex = ((FocusedMenuIndex - 1) % Count + Count) % Count;
}

void ASLHUD::NavigateMenuDown()
{
	const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	const USLInvestigationDirector* Campaign = GetWorld() ? GetWorld()->GetSubsystem<USLInvestigationDirector>() : nullptr;
	FString T, S; TArray<FString> Ids, Labels;
	BuildMenuDescriptor(GM, Campaign, T, S, Ids, Labels);
	const int32 Count = FMath::Max(1, Ids.Num());
	FocusedMenuIndex = (FocusedMenuIndex + 1) % Count;
}

void ASLHUD::AdjustFocusedMenu(float DirectionSign)
{
	ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	const USLInvestigationDirector* Campaign = GetWorld() ? GetWorld()->GetSubsystem<USLInvestigationDirector>() : nullptr;
	if (!GM || !GM->IsMenuOverlayActive()) return;

	FString T, S; TArray<FString> Ids, Labels;
	BuildMenuDescriptor(GM, Campaign, T, S, Ids, Labels);
	if (Ids.Num() == 0) return;
	const int32 SafeFocus = (FocusedMenuIndex % Ids.Num() + Ids.Num()) % Ids.Num();
	const FString& ActionId = Ids[SafeFocus];

	if (ActionId == TEXT("Sensitivity"))
	{
		GM->SaveState.Settings.MouseSensitivity = FMath::Clamp(GM->SaveState.Settings.MouseSensitivity + DirectionSign * 0.10f, 0.25f, 1.80f);
		GM->SaveCurrentState();
	}
	else if (ActionId == TEXT("Gamma"))
	{
		GM->SaveState.Settings.GammaOffset = FMath::Clamp(GM->SaveState.Settings.GammaOffset + DirectionSign * 0.10f, -1.0f, 1.0f);
		GM->SaveCurrentState();
	}
	else if (ActionId == TEXT("HeadBob"))
	{
		GM->SaveState.Settings.bReduceHeadBob = !GM->SaveState.Settings.bReduceHeadBob;
		GM->SaveCurrentState();
	}
	else if (ActionId == TEXT("InvertY"))
	{
		GM->SaveState.Settings.bInvertLookY = !GM->SaveState.Settings.bInvertLookY;
		GM->SaveCurrentState();
	}
}

bool ASLHUD::ActivateFocusedMenuItem()
{
	ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	USLInvestigationDirector* Campaign = GetWorld() ? GetWorld()->GetSubsystem<USLInvestigationDirector>() : nullptr;
	if (!GM || !GM->IsMenuOverlayActive()) return false;

	FString T, S; TArray<FString> Ids, Labels;
	BuildMenuDescriptor(GM, Campaign, T, S, Ids, Labels);
	if (Ids.Num() == 0) return false;
	const int32 SafeFocus = (FocusedMenuIndex % Ids.Num() + Ids.Num()) % Ids.Num();
	const FString& ActionId = Ids[SafeFocus];

	if (ActionId == TEXT("Resume"))
	{
		GM->SetPauseMenuOpen(false);
		return true;
	}
	if (ActionId == TEXT("Sensitivity") || ActionId == TEXT("Gamma") || ActionId == TEXT("HeadBob") || ActionId == TEXT("InvertY"))
	{
		AdjustFocusedMenu(1.0f);
		return true;
	}
	if (ActionId == TEXT("Controls"))
	{
		GM->bShowControlsOverlay = true;
		FocusedMenuIndex = 0;
		return true;
	}
	if (ActionId == TEXT("CloseControls"))
	{
		GM->bShowControlsOverlay = false;
		FocusedMenuIndex = 0;
		return true;
	}
	if (ActionId == TEXT("NewInvestigation"))
	{
		GM->SaveState.RunSeed = FMath::Max(1051, (GM->SaveState.RunSeed % 8999) + 137);
		GM->SaveState.CurrentAct = 1;
		GM->SaveState.EvidenceKeysFound = 0;
		GM->SaveState.SecretCluesFound = 0;
		GM->SaveState.CollectedEvidenceIds.Reset();
		GM->SaveState.bLockdownDisarmed = false;
		GM->SaveState.bResumeSavedRun = false;
		GM->SaveCurrentState();
		if (UGameplayStatics::GetPlayerController(GetWorld(), 0))
		{
			UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("/Game/Maps/L_SuburbanHouse")));
		}
		return true;
	}
	if (ActionId == TEXT("ContinueInvestigation"))
	{
		GM->SaveState.bResumeSavedRun = GM->HasSavedProgress();
		GM->SaveCurrentState();
		if (UGameplayStatics::GetPlayerController(GetWorld(), 0))
		{
			UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("/Game/Maps/L_SuburbanHouse")));
		}
		return true;
	}
	if (ActionId == TEXT("RetryRun"))
	{
		GM->ResetRunForRetry();
		FocusedMenuIndex = 0;
		return true;
	}
	if (ActionId == TEXT("SaveQuit") || ActionId == TEXT("ReturnMainMenu"))
	{
		GM->SaveCurrentState();
		if (UGameplayStatics::GetPlayerController(GetWorld(), 0))
		{
			UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("/Game/Maps/L_MainMenu")));
		}
		return true;
	}
	if (ActionId == TEXT("QuitGame"))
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
	const ASLGameMode* GM = Cast<ASLGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	const USLInvestigationDirector* Campaign = GetWorld() ? GetWorld()->GetSubsystem<USLInvestigationDirector>() : nullptr;
	if (!GM || !GM->IsMenuOverlayActive()) return false;

	FVector2D ViewSize = OverrideViewSize;
	if (ViewSize.X <= 0.0f || ViewSize.Y <= 0.0f)
	{
		ViewSize = GetEffectiveViewportSize();
	}
	if (ViewSize.X <= 0.0f || ViewSize.Y <= 0.0f) return false;

	FString T, S; TArray<FString> Ids, Labels;
	BuildMenuDescriptor(GM, Campaign, T, S, Ids, Labels);
	const FSLHudLayoutSnapshot Layout = ComputeMenuVariantLayout(ViewSize.X, ViewSize.Y, Ids.Num(), Ids, Labels);

	for (int32 i = 0; i < Layout.MenuButtons.Num(); ++i)
	{
		if (Layout.MenuButtons[i].Rect.IsInside(ScreenPos))
		{
			FocusedMenuIndex = i;
			const FString& ActionId = Layout.MenuButtons[i].ActionId;
			if (ActionId == TEXT("Sensitivity") || ActionId == TEXT("Gamma"))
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
