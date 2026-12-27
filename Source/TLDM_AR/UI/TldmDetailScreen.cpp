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
	AddH(Header, MakeGlassButton(MakeIconButton(TEXT("back"), TEXT("Back"), 24, 36.f, TldmColors::Clear(), TldmColors::Heading(), FMargin(24.f, 14.f), 999.f,
		[PC]() { if (PC) { PC->ShowScreen(ETldmScreen::Collection); } }), 999.f, TldmColors::Bone()));
	AddV(Column, Header, FMargin(40.f, 24.f, 40.f, 8.f));

	UVerticalBox* Content = MakeScrollContent(Column, FMargin(40.f, 16.f, 40.f, 24.f));
	if (!Exhibit)
	{
		AddV(Content, MakeText(TEXT("Exhibit not found."), 28, TldmColors::Ink()));
		return;
	}

	AddV(Content, MakeTurntable());

	// ---- Name ------------------------------------------------------------------------
	AddV(Content, MakeText(Exhibit->Name, 44, TldmColors::Heading(), true), FMargin(0.f, 28.f, 0.f, 0.f));
	AddV(Content, MakeText(FString::Printf(TEXT("%s  \u00B7  %s"), *Exhibit->Category, *Exhibit->Era), 22, TldmColors::BrassDark(), true),
		FMargin(0.f, 6.f, 0.f, 0.f));

	// ---- Progress and skins (this vehicle only) -----------------------------------------
	AddV(Content, MakeProgressCard(*Exhibit), FMargin(0.f, 28.f, 0.f, 0.f));
	AddV(Content, MakeSkinsCard(*Exhibit), FMargin(0.f, 16.f, 0.f, 0.f));

	// ---- About this vehicle: role, service record and the parts the app covers -----------
	AddV(Content, MakeText(TEXT("About"), 30, TldmColors::Heading(), true), FMargin(0.f, 32.f, 0.f, 10.f));
	AddV(Content, MakeText(Exhibit->Role, 24, TldmColors::Ink(), true));
	AddV(Content, MakeText(Exhibit->Summary, 23, TldmColors::Muted()), FMargin(0.f, 10.f, 0.f, 0.f));
	TArray<FString> PartNames;
	for (const FTldmHotspot& Spot : Exhibit->Hotspots)
	{
		PartNames.Add(Spot.Title);
	}
	if (PartNames.Num() > 0)
	{
		AddV(Content, MakeText(FString::Printf(TEXT("Parts to discover in AR: %s."), *FString::Join(PartNames, TEXT(", "))), 21, TldmColors::Muted()),
			FMargin(0.f, 12.f, 0.f, 0.f));
	}

	// ---- Sticky action -------------------------------------------------------------
	AddV(Column, MakeBox(TldmColors::Bone(), 0.f, FMargin(40.f, 16.f, 40.f, 24.f),
		MakeSizeBox(MakeGlassButton(MakeIconButton(TEXT("ar"), TEXT("Explore in AR"), 30, 48.f, TldmColors::Clear(), TldmColors::White(), FMargin(0.f), 28.f,
			[PC]() { if (PC) { PC->LaunchAR(); } }), 28.f, TldmColors::Bone(), BrassGlass()), 0.f, 112.f)));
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

	AddToOverlay(Stage, MakeText(TEXT("Drag to turn"), 20, TldmColors::White(0.8f), false, false), HAlign_Center, VAlign_Bottom, FMargin(24.f));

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

	return MakeSizeBox(Stage, 0.f, 560.f);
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

	// Title row: this vehicle's own points. Each vehicle has its own pool.
	UHorizontalBox* Title = MakeHBox();
	AddH(Title, MakeText(TEXT("Your progress"), 26, TldmColors::Heading(), true, false), FMargin(0.f), true);
	AddH(Title, MakeChip(FString::Printf(TEXT("%d PTS"), Progress->GetExhibitPoints(Exhibit.Id)), TldmColors::Brass(), TldmColors::White()));
	AddV(Box, Title, FMargin(0.f, 0.f, 0.f, 16.f));

	// One small column per level.
	auto AddStat = [this](UHorizontalBox* Row, const FString& Level, const FString& Value, bool bDone)
	{
		UVerticalBox* Cell = MakeVBox();
		AddV(Cell, MakeText(Level, 18, TldmColors::Muted(), true, false));
		AddV(Cell, MakeText(Value, 22, bDone ? TldmColors::BrassDark() : TldmColors::Heading(), true, false), FMargin(0.f, 4.f, 0.f, 0.f));
		AddH(Row, Cell, FMargin(0.f, 0.f, 12.f, 0.f), true, VAlign_Top);
	};

	const int32 Parts = Exhibit.Hotspots.Num();
	const int32 Read = Progress->GetReadCount(Exhibit.Id);
	const int32 Correct = Progress->GetCorrectCount(Exhibit);
	const int32 Best = Progress->GetBestMissionScore(Exhibit.Id);

	UHorizontalBox* Stats = MakeHBox();
	AddStat(Stats, TEXT("1 EXPLORE"), FString::Printf(TEXT("%d / %d read"), Read, Parts), Progress->IsExploreDone(Exhibit.Id));
	AddStat(Stats, TEXT("2 DISCOVER"), FString::Printf(TEXT("%d / %d right"), Correct, Parts), Parts > 0 && Correct >= Parts);
	AddStat(Stats, TEXT("3 COMMAND"), Exhibit.Mission.IsValid() ? (Best > 0 ? FString::Printf(TEXT("Best %d"), Best) : FString(TEXT("Not played")))
		: FString(TEXT("Free drive")), Best > 0);
	AddV(Box, Stats);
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
	const int32 Points = Progress->GetExhibitPoints(Exhibit.Id);
	AddV(Box, MakeText(TEXT("Skins"), 26, TldmColors::Heading(), true, false));
	AddV(Box, MakeText(FString::Printf(TEXT("Unlocked with %s points from Discover and Command. You can also switch skins in AR."), *Exhibit.ShortName),
		19, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 16.f));

	for (const FTldmSkin& Skin : Progress->GetSkins())
	{
		const bool bUnlocked = Progress->IsSkinUnlocked(Exhibit.Id, Skin);
		const bool bChosen = Selected && Selected->Id == Skin.Id;

		FLinearColor Primary = TldmColors::Line();
		FLinearColor Secondary = TldmColors::Line();
		Skin.GetPrimary(Primary);
		Skin.GetSecondary(Secondary);
		if (!bUnlocked)
		{
			// Locked skins are greyed out: the swatch loses its colour and the whole row fades.
			const float PrimaryGrey = Primary.GetLuminance();
			const float SecondaryGrey = Secondary.GetLuminance();
			Primary = FLinearColor(PrimaryGrey, PrimaryGrey, PrimaryGrey, 1.f);
			Secondary = FLinearColor(SecondaryGrey, SecondaryGrey, SecondaryGrey, 1.f);
		}
		UHorizontalBox* Swatch = MakeHBox();
		AddH(Swatch, MakeSizeBox(MakeBox(Primary, 10.f, FMargin(0.f)), 34.f, 52.f));
		AddH(Swatch, MakeSizeBox(MakeBox(Secondary, 10.f, FMargin(0.f)), 18.f, 52.f), FMargin(4.f, 0.f, 0.f, 0.f));

		UVerticalBox* Text = MakeVBox();
		AddV(Text, MakeText(Skin.Name, 24, bUnlocked ? TldmColors::Heading() : TldmColors::Muted(), true, false));
		const FString Status = bChosen ? FString(TEXT("In use"))
			: (bUnlocked ? FString(TEXT("Tap to use")) : FString::Printf(TEXT("Locked  \u00B7  %d more points"), Skin.Points - Points));
		AddV(Text, MakeText(Status, 19, bChosen ? TldmColors::BrassDark() : TldmColors::Muted(), bChosen, false));

		UHorizontalBox* Row = MakeHBox();
		AddH(Row, Swatch);
		AddH(Row, Text, FMargin(20.f, 0.f, 0.f, 0.f), true);

		UWidget* Item = MakeOutlineBox(bChosen ? TldmColors::BrassTint() : TldmColors::Clear(), bChosen ? TldmColors::Brass() : TldmColors::Line(),
			18.f, FMargin(18.f, 14.f), Row);
		if (!bUnlocked)
		{
			Item->SetRenderOpacity(0.45f);
		}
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
