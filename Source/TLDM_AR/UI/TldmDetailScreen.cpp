#include "UI/TldmDetailScreen.h"
#include "UI/TldmTouchPad.h"
#include "UI/TldmTurnScale.h"
#include "AR/TldmColors.h"
#include "AR/TldmPreviewStudio.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmProgress.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/TextureRenderTarget2D.h"

namespace
{
	constexpr float ResumeAutoRotateSeconds = 4.f;
	constexpr float HeroHeight = 372.f;          // dp
	constexpr float NameScrolledAway = Dp(370.f);
	constexpr float TurnSlop = 12.f;             // sideways movement before a drag turns the vehicle
	constexpr float ScrollSlop = Dp(16.f);       // up or down movement before a drag scrolls: more, because a thumb often starts with a small wobble
}

void UTldmDetailScreen::BuildUI(UCanvasPanel* Root)
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Page(), true);
	if (!Exhibit || !Progress)
	{
		return;
	}
	UVerticalBox* Content = MakeScrollContent(Column, FMargin(0.f, 0.f, 0.f, Dp(28.f)));
	Scroll = Cast<UScrollBox>(Content->GetParent());
	AddV(Content, MakeTurntable());

	UVerticalBox* Page = MakeVBox();
	AddV(Content, Page, FMargin(Dp(20.f), Dp(6.f), Dp(20.f), 0.f));
	AddV(Page, MakeText(Exhibit->Name, 28.f, TldmColors::Ink(), ETldmFont::Title));
	AddV(Page, MakeText(FString::Printf(TEXT("%s. Drag the %s to turn it."), *Exhibit->Era, Exhibit->GetWord()), 16.f, TldmColors::Mute()), FMargin(0.f, Dp(2.f), 0.f, Dp(8.f)));

	// ---- Levels -----------------------------------------------------------------------------
	const int32 Parts = Exhibit->Hotspots.Num();
	const int32 Read = FMath::Min(Progress->GetReadCount(Exhibit->Id), Parts);
	const int32 Correct = Progress->GetCorrectCount(*Exhibit);
	const int32 Best = Progress->GetBestMissionScore(Exhibit->Id);
	const int32 MaxScore = FMath::Max(Exhibit->Mission.GetMaxScore(), 1);
	AddV(Page, MakeLevelRow(ETldmARMode::Explore, TEXT("Explore"),
		Read >= Parts ? FString::Printf(TEXT("All %d parts read"), Parts) : Read > 0 ? FString::Printf(TEXT("%d of %d parts read"), Read, Parts) : FString(TEXT("Not started yet")),
		Read, Parts));
	AddV(Page, MakeLine());
	AddV(Page, MakeLevelRow(ETldmARMode::Discover, TEXT("Discover"),
		Progress->GetAnsweredCount(*Exhibit) > 0 ? FString::Printf(TEXT("%d of %d right"), Correct, Parts) : FString(TEXT("Not played yet")), Correct, Parts));
	AddV(Page, MakeLine());
	AddV(Page, MakeLevelRow(ETldmARMode::Operate, TEXT("Command"),
		!Exhibit->Mission.IsValid() ? FString(TEXT("Free drive")) : Best > 0 ? FString::Printf(TEXT("Best %d of %d"), Best, MaxScore) : FString(TEXT("Not played yet")),
		Best > 0 ? FMath::Clamp(FMath::FloorToInt(5.f * Best / MaxScore), 1, 5) : 0, 5));

	// ---- Skins --------------------------------------------------------------------------------
	UHorizontalBox* SkinHead = MakeHBox();
	AddH(SkinHead, MakeText(TEXT("Skins"), 24.f, TldmColors::Ink(), ETldmFont::Title, false), FMargin(0.f), true, VAlign_Bottom);
	AddH(SkinHead, MakeText(FString::Printf(TEXT("%s pts"), *FText::AsNumber(Progress->GetExhibitPoints(Exhibit->Id)).ToString()), 22.f, TldmColors::Accent(), ETldmFont::Title, false),
		FMargin(0.f), false, VAlign_Bottom);
	AddV(Page, SkinHead, FMargin(0.f, Dp(26.f), 0.f, 0.f));
	AddV(Page, MakeText(FString::Printf(TEXT("Points from this %s unlock its skins."), Exhibit->GetWord()), 16.f, TldmColors::Mute()), FMargin(0.f, Dp(2.f), 0.f, Dp(14.f)));
	SkinArea = MakeVBox();
	AddV(Page, SkinArea);
	RebuildSkins();

	// ---- Story ----------------------------------------------------------------------------------
	AddV(Page, MakeText(FString::Printf(TEXT("About this %s"), Exhibit->GetWord()), 24.f, TldmColors::Ink(), ETldmFont::Title), FMargin(0.f, Dp(26.f), 0.f, Dp(6.f)));
	AddV(Page, MakeText(Exhibit->Summary, 17.f, TldmColors::Ink()));

	// ---- Always in reach ---------------------------------------------------------------------------
	AddV(Column, MakeLine());
	AddV(Column, MakeBox(TldmColors::Page(), 0.f, FMargin(Dp(20.f), Dp(12.f), Dp(20.f), Dp(18.f)),
		MakeSafe(MakeMainButton(TEXT("ar"), TEXT("Start in AR"), [PC]() { PC->LaunchAR(); }), false, true)));

	UOverlay* TitleRow = MakeOverlay();
	AddToOverlay(TitleRow, MakeText(Exhibit->GetShortName(), 20.f, TldmColors::Ink(), ETldmFont::Title, false), HAlign_Left, VAlign_Center, FMargin(Dp(76.f), 0.f, Dp(20.f), 0.f));
	SmallTitle = MakeBox(TldmColors::Page(), 0.f, FMargin(0.f), MakeSafe(MakeSizeBox(TitleRow, 0.f, Dp(64.f)), true, false));
	SmallTitle->SetVisibility(ESlateVisibility::HitTestInvisible);
	SmallTitle->SetRenderOpacity(0.f);
	AddToCanvas(Root, SmallTitle, FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0.f), FVector2D::ZeroVector, true);

	UOverlay* Corner = MakeOverlay();
	Corner->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToOverlay(Corner, MakeBackButton(TldmColors::SkyA(), [PC]() { PC->GoBack(); }), HAlign_Left, VAlign_Top, FMargin(Dp(16.f), Dp(8.f), 0.f, 0.f));
	AddToCanvas(Root, MakeSafe(Corner, true, false), FAnchors(0.f, 0.f), FMargin(0.f), FVector2D::ZeroVector, true);
}

UWidget* UTldmDetailScreen::MakeTurntable()
{
	ATldmPlayerController* PC = GetAppController();
	ATldmPreviewStudio* Studio = PC ? PC->GetStudio() : nullptr;

	UCanvasPanel* Stage = MakeScenery();
	if (Studio && Studio->GetRenderTarget())
	{
		// The studio's picture already holds the sky and the large number behind the vehicle.
		UImage* Preview = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		FSlateBrush Brush;
		Brush.SetResourceObject(Studio->GetRenderTarget());
		Brush.ImageSize = FVector2D(Dp(HeroHeight), Dp(HeroHeight));
		Preview->SetBrush(Brush);
		AddToCanvas(Stage, Preview, FAnchors(0.5f, 0.f), FMargin(0.f, 0.f, Dp(HeroHeight), Dp(HeroHeight)), FVector2D(0.5f, 0.f));
	}
	TurnScale = CreateWidget<UTldmTurnScale>(this, UTldmTurnScale::StaticClass());
	AddToCanvas(Stage, TurnScale, FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0.f, Dp(320.f), 0.f, Dp(50.f)));

	UTldmTouchPad* Pad = MakeTouchPad();
	TWeakObjectPtr<UTldmTouchPad> WeakPad(Pad);
	Pad->OnPad = [this, Studio, WeakPad](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		if (!Studio || !Scroll || !WeakPad.IsValid())
		{
			return;
		}
		// Measured on the screen, because the turntable itself moves along when the page scrolls.
		const FGeometry& Geometry = WeakPad->GetCachedGeometry();
		const FVector2D Finger = FVector2D(Geometry.LocalToAbsolute(Local)) / FMath::Max(static_cast<float>(Geometry.GetAccumulatedLayoutTransform().GetScale()), 0.01f);
		const FVector2D Travel = Finger - DragStart;
		switch (Event)
		{
		case ETldmPadEvent::Pressed:
			bDragging = true;
			bTurning = false;
			bScrolling = false;
			DragStart = Finger;
			DragScroll = Scroll->GetScrollOffset();
			Studio->SetAutoRotate(false);
			break;
		case ETldmPadEvent::Moved:
			if (!bTurning && !bScrolling)
			{
				const double Sideways = FMath::Abs(Travel.X);
				const double Upright = FMath::Abs(Travel.Y);
				bTurning = Sideways > TurnSlop && Sideways >= Upright * 0.6;
				bScrolling = !bTurning && Upright > ScrollSlop;
				LastDragX = static_cast<float>(Finger.X);
				if (bScrolling)
				{
					DragStart = Finger; // the page starts to move from here, without a jump
					break;
				}
			}
			if (bTurning)
			{
				Studio->AddYaw(-(static_cast<float>(Finger.X) - LastDragX) / FMath::Max(1.f, static_cast<float>(Size.X)) * 180.f);
				LastDragX = static_cast<float>(Finger.X);
			}
			else if (bScrolling)
			{
				Scroll->SetScrollOffset(FMath::Clamp(DragScroll - static_cast<float>(Travel.Y), 0.f, FMath::Max(Scroll->GetScrollOffsetOfEnd(), 0.f)));
			}
			break;
		case ETldmPadEvent::Released:
			bDragging = false;
			IdleTime = 0.f;
			break;
		}
	};
	AddToCanvas(Stage, Pad, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	return MakeSizeBox(Stage, 0.f, Dp(HeroHeight));
}

UWidget* UTldmDetailScreen::MakeLevelRow(ETldmARMode Level, const FString& Title, const FString& Status, int32 Done, int32 Total)
{
	ATldmPlayerController* PC = GetAppController();
	UHorizontalBox* Line = MakeHBox();
	AddH(Line, MakeText(Title, 16.5f, TldmColors::Ink(), ETldmFont::TextBold, false), FMargin(0.f), true);
	AddH(Line, MakeText(Status, 15.f, TldmColors::Mute(), ETldmFont::Text, false));
	UVerticalBox* Words = MakeVBox();
	AddV(Words, Line);
	AddV(Words, MakeTicks(Done, Total, TldmColors::Accent(), TldmColors::Line()), FMargin(0.f, Dp(5.f), 0.f, 0.f));

	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeSizeBox(MakeText(FString::FromInt(static_cast<int32>(Level) + 1), 28.f, TldmColors::Accent(), ETldmFont::Title, false), Dp(18.f), 0.f));
	AddH(Row, Words, FMargin(Dp(14.f), 0.f, Dp(10.f), 0.f), true);
	if (UImage* Arrow = MakeIcon(TEXT("next"), Dp(26.f), TldmColors::Mute()))
	{
		AddH(Row, Arrow, FMargin(0.f, 0.f, Dp(-6.f), 0.f));
	}
	return MakeSizeBox(MakeButton(Row, TldmColors::Clear(), 0.f, FMargin(0.f), [PC, Level]() { PC->LaunchAR(Level); }), 0.f, Dp(64.f));
}

void UTldmDetailScreen::RebuildSkins()
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC->GetSelectedExhibit();
	const UTldmProgressSubsystem* Progress = PC->GetProgress();
	const FTldmSkin* Selected = Progress->GetSelectedSkin(Exhibit->Id);
	const TArray<FTldmSkin>& Skins = Progress->GetSkins();
	SkinArea->ClearChildren();
	UHorizontalBox* Row = nullptr;
	for (int32 i = 0; i < Skins.Num(); ++i)
	{
		const FTldmSkin& Skin = Skins[i];
		const bool bUnlocked = Progress->IsSkinUnlocked(Exhibit->Id, Skin);
		const bool bChosen = Selected && Selected->Id == Skin.Id;
		if (i % 2 == 0)
		{
			Row = MakeHBox();
			AddV(SkinArea, Row, FMargin(0.f, i > 0 ? Dp(12.f) : 0.f, 0.f, 0.f));
		}

		UCanvasPanel* Card = MakeScenery();
		AddToCanvas(Card, MakeOutlineBox(TldmColors::Plate(), bChosen ? TldmColors::Brass() : TldmColors::Line(), Dp(16.f), FMargin(0.f), nullptr, Dp(bChosen ? 3.f : 1.5f)),
			FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
		if (UImage* Picture = MakePicture(FString::Printf(TEXT("vehicles/%s_%s_above"), *Exhibit->Id, *Skin.Id), Dp(172.f),
			bUnlocked ? FLinearColor::White : FLinearColor(0.6f, 0.65f, 0.7f, 0.45f)))
		{
			Place(Card, Picture, -10.f, -8.f);
		}
		UVerticalBox* Words = MakeVBox();
		AddV(Words, MakeText(Skin.Name, 15.f, TldmColors::Ink(), ETldmFont::TextBold, false));
		AddV(Words, MakeText(bChosen ? FString(TEXT("In use")) : bUnlocked ? FString(TEXT("Tap to use"))
			: FString::Printf(TEXT("%s points to go"), *FText::AsNumber(Skin.Points - Progress->GetExhibitPoints(Exhibit->Id)).ToString()), 13.5f, TldmColors::Mute(), ETldmFont::Text, false));
		AddToCanvas(Card, Words, FAnchors(0.f, 1.f), FMargin(Dp(12.f), Dp(-8.f), 0.f, 0.f), FVector2D(0.f, 1.f), true);

		UWidget* Item = MakeSizeBox(Card, 0.f, Dp(124.f));
		if (bUnlocked && !bChosen)
		{
			const FString SkinId = Skin.Id;
			Item = MakeButton(Item, TldmColors::Clear(), Dp(16.f), FMargin(0.f), [this, PC, SkinId]()
			{
				PC->SelectSkin(SkinId);
				RebuildSkins();
			});
		}
		AddH(Row, Item, FMargin(i % 2 ? Dp(12.f) : 0.f, 0.f, 0.f, 0.f), true);
	}
}

void UTldmDetailScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const ATldmPlayerController* PC = GetAppController();
	ATldmPreviewStudio* Studio = PC ? PC->GetStudio() : nullptr;
	if (!Studio || !Scroll)
	{
		return;
	}
	// Resume the slow spin after the visitor stops touching it.
	if (!bDragging)
	{
		IdleTime += InDeltaTime;
		if (IdleTime > ResumeAutoRotateSeconds)
		{
			Studio->SetAutoRotate(true);
		}
	}
	TurnScale->Yaw = Studio->GetYaw();
	SmallTitle->SetRenderOpacity(FMath::FInterpTo(SmallTitle->GetRenderOpacity(), Scroll->GetScrollOffset() > NameScrolledAway ? 1.f : 0.f, InDeltaTime, 14.f));
}
