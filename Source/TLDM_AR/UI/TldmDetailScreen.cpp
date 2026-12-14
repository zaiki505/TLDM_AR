#include "UI/TldmDetailScreen.h"
#include "UI/TldmTouchPad.h"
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
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/TextureRenderTarget2D.h"

namespace
{
	constexpr float ResumeAutoRotateSeconds = 4.f;
}

void UTldmDetailScreen::BuildUI(UCanvasPanel* Root)
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;

	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Bone());

	// ---- Header ----------------------------------------------------------------
	UHorizontalBox* Header = MakeHBox();
	AddH(Header, Springy(MakeIconButton(TEXT("back"), TEXT("Back"), 24, 36.f, TldmColors::Paper(), TldmColors::Heading(), FMargin(24.f, 14.f), 999.f,
		[PC]() { if (PC) { PC->ShowScreen(ETldmScreen::Collection); } })));
	AddH(Header, MakeText(TEXT("Exhibit profile"), 24, TldmColors::Muted(), true, false, ETextJustify::Right), FMargin(0.f), true);
	AddV(Column, Header, FMargin(40.f, 24.f, 40.f, 8.f));

	UVerticalBox* Content = MakeScrollContent(Column, FMargin(40.f, 16.f, 40.f, 24.f));
	if (!Exhibit)
	{
		AddV(Content, MakeText(TEXT("Exhibit not found."), 28, TldmColors::Ink()));
		return;
	}

	AddV(Content, MakeTurntable());

	// ---- Identity ----------------------------------------------------------------
	UHorizontalBox* Tags = MakeHBox();
	AddH(Tags, MakeChip(Exhibit->Category.ToUpper(), TldmColors::Navy(), TldmColors::White()), FMargin(0.f, 0.f, 12.f, 0.f));
	AddH(Tags, MakeChip(TEXT("AR READY"), TldmColors::Cyan(), TldmColors::OnAccent()));
	AddV(Content, Tags, FMargin(0.f, 32.f, 0.f, 18.f), HAlign_Left);

	AddV(Content, MakeText(Exhibit->Name, 46, TldmColors::Heading(), true));
	AddV(Content, MakeText(Exhibit->Era, 24, TldmColors::BrassDark(), true), FMargin(0.f, 6.f, 0.f, 18.f));
	AddV(Content, MakeText(Exhibit->Role, 26, TldmColors::Ink()));

	// ---- Game progress and skins (CR-01) ---------------------------------------------
	AddV(Content, MakeText(TEXT("Your progress"), 31, TldmColors::Heading(), true), FMargin(0.f, 36.f, 0.f, 12.f));
	AddV(Content, MakeProgressCard(*Exhibit));
	AddV(Content, MakeText(TEXT("Skins"), 31, TldmColors::Heading(), true), FMargin(0.f, 36.f, 0.f, 12.f));
	AddV(Content, MakeSkinsCard(*Exhibit));

	AddV(Content, MakeText(TEXT("Service record"), 31, TldmColors::Heading(), true), FMargin(0.f, 36.f, 0.f, 12.f));
	AddV(Content, MakeText(Exhibit->Summary, 24, TldmColors::Muted()));

	// ---- Components accordion -----------------------------------------------------
	AddV(Content, MakeText(TEXT("Components"), 31, TldmColors::Heading(), true), FMargin(0.f, 36.f, 0.f, 16.f));
	for (int32 i = 0; i < Exhibit->Hotspots.Num(); ++i)
	{
		AddV(Content, MakeAccordionItem(i, Exhibit->Hotspots[i]), FMargin(0.f, 0.f, 0.f, 12.f));
	}

	// ---- Sticky action -------------------------------------------------------------
	AddV(Column, MakeBox(TldmColors::Bone(), 0.f, FMargin(40.f, 16.f, 40.f, 24.f),
		MakeSizeBox(Springy(MakeIconButton(TEXT("ar"), TEXT("Explore in AR"), 30, 48.f, TldmColors::Brass(), TldmColors::White(), FMargin(0.f), 28.f,
			[PC]() { if (PC) { PC->LaunchAR(); } })), 0.f, 112.f)));
}

UWidget* UTldmDetailScreen::MakeTurntable()
{
	ATldmPlayerController* PC = GetAppController();
	ATldmPreviewStudio* Studio = PC ? PC->GetStudio() : nullptr;

	UOverlay* Stage = MakeOverlay();
	AddToOverlay(Stage, MakeBox(TldmColors::Navy(), 32.f, FMargin(0.f)), HAlign_Fill, VAlign_Fill);

	if (Studio && Studio->GetRenderTarget())
	{
		UImage* Preview = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		FSlateBrush Brush;
		Brush.SetResourceObject(Studio->GetRenderTarget());
		Brush.ImageSize = FVector2D(600.f, 600.f);
		Preview->SetBrush(Brush);
		AddToOverlay(Stage, Preview, HAlign_Center, VAlign_Center, FMargin(10.f));
	}

	// Rotational angle tag confirms the model is calibrated and responding.
	AddToOverlay(Stage, MakeChip(TEXT("360 VIEW"), TldmColors::Brass(), TldmColors::White(), 18), HAlign_Left, VAlign_Top, FMargin(24.f));
	AngleText = MakeText(TEXT("000 deg"), 20, TldmColors::OnAccent(), true, false);
	AddToOverlay(Stage, MakeBox(TldmColors::Cyan(), 999.f, FMargin(18.f, 8.f), AngleText), HAlign_Left, VAlign_Bottom, FMargin(24.f));
	AddToOverlay(Stage, MakeText(TEXT("Drag to rotate"), 20, TldmColors::White(0.8f), false, false), HAlign_Right, VAlign_Bottom, FMargin(28.f));

	UTldmTouchPad* Pad = MakeTouchPad();
	Pad->OnPad = [this, Studio](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		if (!Studio)
		{
			return;
		}
		switch (Event)
		{
		case ETldmPadEvent::Pressed:
			bDragging = true;
			LastDragX = static_cast<float>(Local.X);
			Studio->SetAutoRotate(false);
			break;
		case ETldmPadEvent::Moved:
			Studio->AddYaw(-(static_cast<float>(Local.X) - LastDragX) / FMath::Max(1.f, static_cast<float>(Size.X)) * 360.f);
			LastDragX = static_cast<float>(Local.X);
			break;
		case ETldmPadEvent::Released:
			bDragging = false;
			IdleTime = 0.f;
			break;
		}
	};
	AddToOverlay(Stage, Pad, HAlign_Fill, VAlign_Fill);

	return MakeSizeBox(Stage, 0.f, 640.f);
}

UWidget* UTldmDetailScreen::MakeAccordionItem(int32 Index, const FTldmHotspot& Hotspot)
{
	UTextBlock* Sign = MakeText(TEXT("+"), 32, TldmColors::BrassDark(), true, false);
	AccordionSigns.Add(Sign);

	UHorizontalBox* HeaderRow = MakeHBox();
	AddH(HeaderRow, MakeText(Hotspot.Title, 26, TldmColors::Heading(), true, false), FMargin(0.f), true);
	AddH(HeaderRow, Sign);

	UTextBlock* Body = MakeText(Hotspot.Body, 23, TldmColors::Muted());
	Body->SetVisibility(ESlateVisibility::Collapsed);
	AccordionBodies.Add(Body);

	UButton* HeaderButton = MakeButton(HeaderRow, TldmColors::Clear(), 0.f, FMargin(0.f),
		[this, Index]()
		{
			if (!AccordionBodies.IsValidIndex(Index))
			{
				return;
			}
			const bool bOpen = AccordionBodies[Index]->GetVisibility() != ESlateVisibility::Collapsed;
			AccordionBodies[Index]->SetVisibility(bOpen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
			AccordionSigns[Index]->SetText(FText::FromString(bOpen ? TEXT("+") : TEXT("-")));
		});

	UVerticalBox* Item = MakeVBox();
	AddV(Item, HeaderButton);
	AddV(Item, Body, FMargin(0.f, 12.f, 0.f, 0.f));
	return MakeBox(TldmColors::Paper(), 22.f, FMargin(28.f, 22.f), Item);
}

UWidget* UTldmDetailScreen::MakeProgressCard(const FTldmExhibit& Exhibit)
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	UVerticalBox* Box = MakeVBox();
	if (!Progress)
	{
		return Box;
	}

	auto AddLevel = [this, Box](const FString& Icon, const FString& Title, const FString& Status, bool bDone)
	{
		UHorizontalBox* Row = MakeHBox();
		AddH(Row, MakeIconBadge(Icon, 30.f, 60.f, 18.f, bDone ? TldmColors::Cyan() : TldmColors::BrassTint(),
			bDone ? TldmColors::OnAccent() : TldmColors::BrassDark()));
		UVerticalBox* Text = MakeVBox();
		AddV(Text, MakeText(Title, 24, TldmColors::Heading(), true, false));
		AddV(Text, MakeText(Status, 20, TldmColors::Muted()), FMargin(0.f, 2.f, 0.f, 0.f));
		AddH(Row, Text, FMargin(18.f, 0.f, 0.f, 0.f), true);
		AddV(Box, Row, FMargin(0.f, 0.f, 0.f, 18.f));
	};

	const bool bExplore = Progress->IsExploreDone(Exhibit.Id);
	AddLevel(TEXT("explore"), TEXT("Level 1  \u00B7  Explore"),
		bExplore ? TEXT("Done. Discover is unlocked.") : TEXT("Place, resize and rotate the model to unlock Discover."), bExplore);

	const int32 Total = Exhibit.Hotspots.Num();
	AddLevel(TEXT("search"), TEXT("Level 2  \u00B7  Discover"),
		bExplore ? FString::Printf(TEXT("%d of %d hotspots found, %d correct answers."), Progress->GetFoundCount(Exhibit.Id), Total, Progress->GetCorrectCount(Exhibit))
			: FString(TEXT("Locked until Explore is done.")),
		Total > 0 && Progress->GetCorrectCount(Exhibit) >= Total);

	const int32 Best = Progress->GetBestMissionScore(Exhibit.Id);
	AddLevel(TEXT("operate"), TEXT("Level 3  \u00B7  Command"),
		Exhibit.Mission.IsValid()
			? (Best > 0 ? FString::Printf(TEXT("%s: best score %d of %d."), *Exhibit.Mission.Title, Best, Exhibit.Mission.GetMaxScore())
				: FString::Printf(TEXT("%s: not completed yet."), *Exhibit.Mission.Title))
			: FString(TEXT("Free driving.")),
		Best > 0);

	UHorizontalBox* Points = MakeHBox();
	AddH(Points, MakeText(TEXT("Total points, all exhibits"), 22, TldmColors::Ink(), false, false), FMargin(0.f), true);
	AddH(Points, MakeChip(FString::Printf(TEXT("%d PTS"), Progress->GetTotalPoints()), TldmColors::Brass(), TldmColors::White()));
	AddV(Box, Points);
	return MakeBox(TldmColors::Paper(), 22.f, FMargin(28.f, 24.f), Box);
}

UWidget* UTldmDetailScreen::MakeSkinsCard(const FTldmExhibit& Exhibit)
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	UVerticalBox* Box = MakeVBox();
	if (!Progress || Progress->GetSkins().Num() == 0)
	{
		AddV(Box, MakeText(TEXT("No skins listed in Exhibits.json."), 21, TldmColors::Muted()));
		return MakeBox(TldmColors::Paper(), 22.f, FMargin(28.f, 24.f), Box);
	}

	const FTldmSkin* Selected = Progress->GetSelectedSkin(Exhibit.Id);
	const int32 Total = Progress->GetTotalPoints();
	AddV(Box, MakeText(TEXT("Earn points in Discover and Command to unlock more colour schemes. Tap one to use it."), 20, TldmColors::Muted()),
		FMargin(0.f, 0.f, 0.f, 18.f));

	for (const FTldmSkin& Skin : Progress->GetSkins())
	{
		const bool bUnlocked = Progress->IsSkinUnlocked(Skin);
		const bool bChosen = Selected && Selected->Id == Skin.Id;

		FLinearColor Primary = TldmColors::Line();
		FLinearColor Secondary = TldmColors::Line();
		Skin.GetPrimary(Primary);
		Skin.GetSecondary(Secondary);
		UHorizontalBox* Swatch = MakeHBox();
		AddH(Swatch, MakeSizeBox(MakeBox(Primary, 10.f, FMargin(0.f)), 34.f, 52.f));
		AddH(Swatch, MakeSizeBox(MakeBox(Secondary, 10.f, FMargin(0.f)), 18.f, 52.f), FMargin(4.f, 0.f, 0.f, 0.f));

		UVerticalBox* Text = MakeVBox();
		AddV(Text, MakeText(Skin.Name, 24, bUnlocked ? TldmColors::Heading() : TldmColors::Muted(), true, false));
		const FString Status = bChosen ? FString(TEXT("In use"))
			: (bUnlocked ? FString(TEXT("Unlocked. Tap to use.")) : FString::Printf(TEXT("Locked. %d more points needed."), Skin.Points - Total));
		AddV(Text, MakeText(Status, 19, bChosen ? TldmColors::BrassDark() : TldmColors::Muted(), bChosen, false));

		UHorizontalBox* Row = MakeHBox();
		AddH(Row, Swatch);
		AddH(Row, Text, FMargin(20.f, 0.f, 0.f, 0.f), true);
		AddH(Row, MakeChip(FString::Printf(TEXT("%d PTS"), Skin.Points), bUnlocked ? TldmColors::BrassTint() : TldmColors::Line(),
			bUnlocked ? TldmColors::BrassDark() : TldmColors::Muted(), 17));

		UWidget* Item = MakeOutlineBox(bChosen ? TldmColors::BrassTint() : TldmColors::Clear(), bChosen ? TldmColors::Brass() : TldmColors::Line(),
			18.f, FMargin(18.f, 14.f), Row);
		if (bUnlocked && !bChosen)
		{
			const FString SkinId = Skin.Id;
			Item = Springy(MakeButton(Item, TldmColors::Clear(), 18.f, FMargin(0.f),
				[PC, SkinId]()
				{
					if (PC)
					{
						PC->SelectSkin(SkinId);
						PC->ShowScreen(ETldmScreen::Detail, ETldmTransition::None); // redraw the selection
					}
				}));
		}
		AddV(Box, Item, FMargin(0.f, 0.f, 0.f, 12.f));
	}
	return MakeBox(TldmColors::Paper(), 22.f, FMargin(28.f, 24.f), Box);
}

void UTldmDetailScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ATldmPlayerController* PC = GetAppController();
	ATldmPreviewStudio* Studio = PC ? PC->GetStudio() : nullptr;
	if (!Studio)
	{
		return;
	}
	if (AngleText)
	{
		AngleText->SetText(FText::FromString(FString::Printf(TEXT("%03d deg"), FMath::RoundToInt(Studio->GetYaw()) % 360)));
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
}
