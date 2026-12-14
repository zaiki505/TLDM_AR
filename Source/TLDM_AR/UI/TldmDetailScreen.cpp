#include "UI/TldmDetailScreen.h"
#include "UI/TldmTouchPad.h"
#include "AR/TldmColors.h"
#include "AR/TldmPreviewStudio.h"
#include "Core/TldmPlayerController.h"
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
