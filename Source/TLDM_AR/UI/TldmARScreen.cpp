#include "UI/TldmARScreen.h"
#include "UI/TldmGestureLayer.h"
#include "UI/TldmPinLayer.h"
#include "AR/TldmARManager.h"
#include "AR/TldmColors.h"
#include "AR/TldmExhibitActor.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmProgress.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/SafeZone.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"

namespace
{
	constexpr float ScreenEdge = Dp(12.f);            // gap between the controls and the edge of the screen
	constexpr float LevelBarHeight = Dp(58.f);       // level switch and Tools button
	constexpr float BarBottom = Dp(14.f);
	constexpr float AboveBar = Dp(84.f);        // bottom edge of a panel that stands above the level switch
	constexpr float LowGap = Dp(40.f);          // below a panel that has the bottom of the screen to itself, so it stands clear of the edge
	constexpr float BarInset = Dp(5.f);
	constexpr float ToolsLift = Dp(80.f);       // bottom edge of the open Tools menu
	constexpr float ToolCell = Dp(60.f);        // height of one tool in it, with the gap to the next
	constexpr float ToolHalf = Dp(27.f);        // half of the round glass in that cell
	constexpr int32 SkinTool = 1;               // place of the Skin button in the menu
	constexpr float CardRadius = Dp(22.f);
	constexpr float CardSeed = Dp(10.f);        // size of the drop the card grows from, about the size of a pin

	constexpr float MaxHelmAngle = 120.f;
	constexpr float HelmSize = Dp(116.f);
	constexpr float HelmField = HelmSize / 156.f; // the ring is designed on a field of 156
	constexpr float HelmStep = 6.f;             // degrees of the ring that one piece of the gold arc fills
	constexpr float ThrottleHeight = Dp(168.f);
	constexpr float KnobHeight = Dp(34.f);
	constexpr float KnobGap = Dp(4.f);
	constexpr float ThrottleTravel = ThrottleHeight - KnobHeight - 2.f * KnobGap;

	constexpr float SurfaceMemory = 0.4f;       // seconds

	FString FormatClock(float Seconds)
	{
		const int32 Whole = FMath::CeilToInt(FMath::Max(0.f, Seconds));
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}

	const TCHAR* ActionIconName(ETldmAction Action, bool bPlane, bool bActive)
	{
		switch (Action)
		{
		case ETldmAction::Rotor:   return bPlane ? TEXT("engine") : TEXT("rotor");
		case ETldmAction::Flaps:   return TEXT("flaps");
		case ETldmAction::TakeOff: return bActive ? TEXT("land") : TEXT("takeoff");
		case ETldmAction::Radar:   return TEXT("radar");
		case ETldmAction::Sonar:   return TEXT("sonar");
		case ETldmAction::Patrol:  return TEXT("patrol");
		}
		return TEXT("interact");
	}

	/** The scene behind each vehicle when the camera is off. */
	const TCHAR* SceneName(const FTldmExhibit* Exhibit)
	{
		return !Exhibit || Exhibit->IsShip() ? TEXT("harbour") : Exhibit->IsPlane() ? TEXT("airstrip") : TEXT("deck");
	}

	FString FirstSentence(const FString& Text)
	{
		const int32 End = Text.Find(TEXT(". "));
		return End == INDEX_NONE ? Text : Text.Left(End + 1);
	}

	FString Capital(const FString& Word) { return Word.Left(1).ToUpper() + Word.Mid(1); }
}

// ---------------------------------------------------------------------------
// Build
// ---------------------------------------------------------------------------

void UTldmARScreen::BuildUI(UCanvasPanel* Root)
{
	ATldmPlayerController* PC = GetAppController();

	// Empty areas must let touches through to the gesture layer underneath.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// Gesture layer first, so it sits behind every control and only gets touches on empty screen.
	UTldmGestureLayer* Gestures = CreateWidget<UTldmGestureLayer>(this, UTldmGestureLayer::StaticClass());
	Gestures->SetController(PC);
	AddToCanvas(Root, Gestures, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	// The scene is copied once, before any control is drawn, and all glass on this page reads that copy.
	AddBackdropCapture(Root);

	PinLayer = CreateWidget<UTldmPinLayer>(this, UTldmPinLayer::StaticClass());
	PinLayer->SetController(PC);
	AddToCanvas(Root, PinLayer, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	AddBarrierGlow(Root);

	if (TldmGlass::CanBend())
	{
		CardGlass = AddMorphGlass(Root, CardRadius);
		SetUpMorph(CardMorph, CardGlass);
		ToolsGlass = AddMorphGlass(Root, 999.f, ETldmGlassKind::Control);
		SetUpMorph(SkinsMorph, AddMorphGlass(Root, CardRadius));
	}
	CardMorph.HomeHalf = CardSeed;
	SkinsMorph.HomeHalf = LevelBarHeight * 0.5f;
	SkinsMorph.DropShare = 0.96f;
	SkinsMorph.DropSeconds = 0.34f;

	USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass());
	Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToCanvas(Root, Safe, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	UCanvasPanel* Canvas = MakeCanvas();
	Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Safe->AddChild(Canvas);

	const FAnchors Bottom(0.f, 1.f, 1.f, 1.f);
	const FAnchors Corner(1.f, 1.f);
	auto AddArea = [this, Canvas](const FAnchors& Anchors, const FMargin& Offsets, const FVector2D& Alignment) -> UOverlay*
	{
		UOverlay* Area = MakeOverlay();
		Area->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		AddToCanvas(Canvas, Area, Anchors, Offsets, Alignment, true);
		return Area;
	};

	BuildCommand(Canvas);

	// The card's words. Their glass is drawn by CardGlass, which can reach from the pin to the card.
	CardBody = MakeVBox();
	Card = CardGlass ? MakeBox(TldmColors::Clear(), 0.f, FMargin(Dp(16.f)), CardBody) : MakeGlass(CardBody, CardRadius, FMargin(Dp(16.f)), true);
	Card->SetVisibility(ESlateVisibility::Collapsed); // shown by SetMorphOpen
	CardMorph.Panel = Card;
	CardSlot = AddToCanvas(Canvas, Card, Bottom, FMargin(ScreenEdge, -AboveBar, ScreenEdge, 0.f), FVector2D(0.f, 1.f), true);

	SheetArea = AddArea(Bottom, FMargin(ScreenEdge, -ScreenEdge, ScreenEdge, 0.f), FVector2D(0.f, 1.f));
	SheetArea->SetVisibility(ESlateVisibility::Collapsed);
	SheetSlot = Cast<UCanvasPanelSlot>(SheetArea->Slot);

	BuildModeSwitch(Canvas);
	ToolsColumn = AddArea(Corner, FMargin(-ScreenEdge, -ToolsLift, 0.f, 0.f), FVector2D(1.f, 1.f));
	ToolsColumn->SetVisibility(ESlateVisibility::Collapsed);
	SkinsPanel = AddArea(Bottom, FMargin(ScreenEdge, -LowGap, ScreenEdge, 0.f), FVector2D(0.f, 1.f));
	SkinsPanel->SetVisibility(ESlateVisibility::Collapsed);
	SkinsMorph.Panel = SkinsPanel;
	ToolsButton = AddArea(Corner, FMargin(-ScreenEdge, -BarBottom, 0.f, 0.f), FVector2D(1.f, 1.f));

	UButton* Skip = MakeButton(MakeLabel(FString(), TEXT("Skip"), 15.f, TldmColors::White()), TldmColors::Clear(), 999.f, FMargin(0.f),
		[PC]() { if (PC) { PC->NextDiscoverTarget(); } });
	SkipButton = MakeSizeBox(MakeLiquid(MakeLiquidGlass(Skip, 999.f, FMargin(0.f), ETldmGlassKind::Control, true), Skip, FMargin(0.f, Dp(3.f))), LevelBarHeight, Dp(48.f));
	SkipButton->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Canvas, SkipButton, Corner, FMargin(-ScreenEdge, -Dp(80.f), 0.f, 0.f), FVector2D(1.f, 1.f), true);

	TopArea = AddArea(FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(ScreenEdge, Dp(6.f), ScreenEdge, 0.f), FVector2D::ZeroVector);

	TipText = MakeText(FString(), 15.f, TldmColors::White(), ETldmFont::TextBold);
	TipBox = MakeLiquidGlass(TipText, Dp(19.f), FMargin(Dp(14.f), Dp(9.f)), ETldmGlassKind::Panel, true);
	TipBox->SetVisibility(ESlateVisibility::Collapsed); // shown by RefreshTip

	PromptTitle = MakeText(FString(), 25.f, TldmColors::White(), ETldmFont::Title, true, ETextJustify::Center);
	PromptText = MakeText(FString(), 16.f, TldmColors::White(), ETldmFont::TextBold, true, ETextJustify::Center);
	UVerticalBox* PromptWords = MakeVBox();
	AddV(PromptWords, PromptTitle);
	AddV(PromptWords, PromptText, FMargin(0.f, Dp(1.f), 0.f, 0.f));
	Prompt = MakeLiquidGlass(PromptWords, CardRadius, FMargin(Dp(16.f), Dp(9.f), Dp(16.f), Dp(11.f)), ETldmGlassKind::Panel, true);
	Prompt->SetVisibility(ESlateVisibility::Collapsed); // shown by RefreshPrompt

	UVerticalBox* Messages = MakeVBox();
	Messages->SetVisibility(ESlateVisibility::HitTestInvisible); // the visitor may tap a part right through them
	AddV(Messages, Prompt, FMargin(0.f, 0.f, 0.f, Dp(8.f)));
	AddV(Messages, TipBox);
	TipStack = Messages;
	TipSlot = AddToCanvas(Canvas, Messages, FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(ScreenEdge, Dp(58.f), ScreenEdge, 0.f), FVector2D::ZeroVector, true);

	LastMode = PC ? PC->GetMode() : ETldmARMode::Explore;
	OnModeChanged();
}

UWidget* UTldmARScreen::MakeRound(const FString& Icon, TFunction<void()> OnClick)
{
	UButton* Button = MakeButton(MakeLabel(Icon, FString(), 0.f, TldmColors::White(), Dp(22.f)), TldmColors::Clear(), 999.f, FMargin(0.f), MoveTemp(OnClick));
	return MakeSizeBox(MakeLiquid(MakeLiquidGlass(Button, 999.f, FMargin(0.f), ETldmGlassKind::Control, true), Button, FMargin(Dp(3.f))), Dp(48.f), Dp(48.f));
}

UWidget* UTldmARScreen::MakeSheetButton(const FString& Label, bool bMain, TFunction<void()> OnClick)
{
	UButton* Button = MakeButton(MakeLabel(FString(), Label, 15.5f, bMain ? TldmColors::OnBrass() : TldmColors::White()), TldmColors::Clear(), Dp(14.f),
		FMargin(Dp(6.f), 0.f), MoveTemp(OnClick));
	UWidget* Glass = MakeLiquidGlass(Button, Dp(14.f), FMargin(0.f), ETldmGlassKind::Control, !bMain, bMain ? TldmColors::BrassGlass() : TldmColors::Clear());
	return MakeSizeBox(MakeLiquid(Glass, Button), 0.f, Dp(48.f));
}

UWidget* UTldmARScreen::MakePair(UWidget* Main, UWidget* Other)
{
	UHorizontalBox* Row = MakeHBox();
	AddShare(Row, Main, 1.35f);
	AddShare(Row, Other, 1.f, FMargin(Dp(10.f), 0.f, 0.f, 0.f));
	return Row;
}

UWidget* UTldmARScreen::MakeSheetTitle(const FString& Title)
{
	return MakeText(Title, 21.f, TldmColors::White(), ETldmFont::Title);
}

UWidget* UTldmARScreen::MakeSheetText(const FString& Text)
{
	return MakeText(Text, 15.f, TldmColors::GlassMute());
}

UWidget* UTldmARScreen::MakeStats(const TArray<FStat>& Stats)
{
	UHorizontalBox* Row = MakeHBox();
	for (const FStat& Stat : Stats)
	{
		UVerticalBox* Cell = MakeVBox();
		AddV(Cell, MakeText(Stat.Value, 22.f, TldmColors::White(), ETldmFont::Title, false));
		AddV(Cell, MakeText(Stat.Label, 13.5f, TldmColors::GlassMute()));
		AddH(Row, Cell, FMargin(0.f, 0.f, Dp(6.f), 0.f), true, VAlign_Top);
	}
	return Row;
}

UWidget* UTldmARScreen::MakePrize()
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	if (!Exhibit || PC->GetNewSkin().Id.IsEmpty())
	{
		return nullptr;
	}
	UHorizontalBox* Row = MakeHBox();
	if (UImage* Picture = MakePicture(FString::Printf(TEXT("vehicles/%s_%s_above"), *Exhibit->Id, *PC->GetNewSkin().Id), Dp(76.f)))
	{
		AddH(Row, Picture, FMargin(-Dp(8.f), -Dp(8.f), Dp(8.f), -Dp(8.f)));
	}
	AddH(Row, MakeText(FString::Printf(TEXT("%s skin unlocked"), *PC->GetNewSkin().Name), 15.f, TldmColors::White(), ETldmFont::TextBold), FMargin(0.f), true);
	return Row;
}

UWidget* UTldmARScreen::MakeTool(const FString& Icon, const FString& Label, const FVector2D& Size, float Radius, bool bOn, bool bInMenu,
	TFunction<void()> OnClick, FActionButton* Out)
{
	const FLinearColor Color = bOn ? TldmColors::Navy() : TldmColors::White();
	UImage* IconImage = nullptr;
	UTextBlock* Text = nullptr;
	// White, and tinted by state, so it can change without being rebuilt.
	UButton* Button = MakeButton(MakeStackedLabel(Icon, Label, bInMenu ? 11.5f : 12.f, Dp(20.f), Color, &IconImage, &Text),
		TldmColors::White(), Radius, FMargin(0.f), MoveTemp(OnClick));
	// In the menu one layer draws the glass of all tools, so they can flow out of the Tools button (see TickTools).
	UWidget* Glass = bInMenu && ToolsGlass.IsValid() ? nullptr : MakeLiquidGlass(Button, Radius, FMargin(0.f), ETldmGlassKind::Control, true);
	SetLit(Glass, Button, bOn);
	if (bInMenu)
	{
		LastToolButton = Button;
	}
	if (Out)
	{
		Out->Glass = Glass;
		Out->Button = Button;
		Out->Icon = IconImage;
		Out->Label = Text;
	}
	const FMargin Room = bInMenu ? FMargin(static_cast<float>(Size.X) * 0.5f - ToolHalf, static_cast<float>(Size.Y) * 0.5f - ToolHalf) : FMargin(0.f);
	return MakeSizeBox(MakeLiquid(Glass ? Glass : Button, Button, Room), static_cast<float>(Size.X), static_cast<float>(Size.Y));
}

void UTldmARScreen::AddTool(UVerticalBox* Column, UWidget* Tool)
{
	AddV(Column, Tool);
	FToolDrop& Drop = ToolDrops.AddDefaulted_GetRef();
	Drop.Holder = Tool;
	Drop.Button = LastToolButton;
	if (ToolsGlass.IsValid())
	{
		Tool->SetRenderOpacity(0.f); // shown by TickTools
	}
}

void UTldmARScreen::SetLit(UWidget* Glass, UButton* Button, bool bOn)
{
	FTldmGlassPiece* Piece = FindGlass(Glass);
	if (Piece)
	{
		Piece->bDark = !bOn;
		Piece->Tint = bOn ? TldmColors::LitGlass() : TldmColors::Clear();
	}
	Button->SetBackgroundColor(bOn && !Piece ? TldmColors::White(0.92f) : TldmColors::Clear());
}

UWidget* UTldmARScreen::MakeAction(ETldmAction Action, const FVector2D& Size, float Radius, bool bInMenu)
{
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();
	const bool bOn = Exhibit->IsActionActive(Action);
	FActionButton Entry;
	Entry.Action = Action;
	UWidget* Tool = MakeTool(ActionIconName(Action, Exhibit->IsPlane(), bOn), Exhibit->GetActionLabel(Action, bOn), Size, Radius, bOn, bInMenu,
		[PC, Action]() { PC->TriggerAction(Action); }, &Entry);
	ActionButtons.Add(Entry);
	return Tool;
}

// ---------------------------------------------------------------------------
// Command controls
// ---------------------------------------------------------------------------

FMargin UTldmARScreen::GetMissionClearInsets()
{
	return FMargin(Dp(16.f), Dp(110.f), Dp(16.f), Dp(194.f));
}

void UTldmARScreen::BuildCommand(UCanvasPanel* Canvas)
{
	ATldmPlayerController* PC = GetAppController();

	// ---- Throttle (left thumb) -------------------------------------------------
	UOverlay* Lever = MakeOverlay();
	AddToOverlay(Lever, MakeLiquidGlass(nullptr, Dp(18.f), FMargin(0.f), ETldmGlassKind::Control, true), HAlign_Fill, VAlign_Fill);
	for (int32 i = 0; i <= 4; ++i) // a mark every 25 %
	{
		UHorizontalBox* Mark = MakeHBox();
		AddH(Mark, MakeSizeBox(MakeBox(TldmColors::White(0.45f), 0.f, FMargin(0.f)), 0.f, Dp(2.f)), FMargin(0.f), true);
		if (i == 0 || i == 4)
		{
			AddH(Mark, MakeText(i == 0 ? TEXT("Stop") : TEXT("Full"), 12.f, TldmColors::GlassMute(), ETldmFont::TextBold, false), FMargin(Dp(4.f), 0.f, 0.f, 0.f));
		}
		ThrottleMarks.Add(Mark);
		AddToOverlay(Lever, MakeSizeBox(Mark, 0.f, Dp(16.f)), HAlign_Fill, VAlign_Bottom,
			FMargin(Dp(9.f), 0.f, Dp(9.f), KnobGap + KnobHeight * 0.5f - Dp(8.f) + ThrottleTravel * i * 0.25f));
	}
	ThrottleText = MakeText(TEXT("Stop"), 17.f, TldmColors::OnBrass(), ETldmFont::Title, false, ETextJustify::Center);
	UOverlay* KnobText = MakeOverlay();
	AddToOverlay(KnobText, ThrottleText, HAlign_Center, VAlign_Center);
	// Held, the knob turns into a lens over the marks. The solid knob lies above the lens and fades; the number stays.
	ThrottleTop = MakeLensTop(Lever, true);
	ThrottleKnob = MakeSizeBox(MakeBox(TldmColors::Brass(), Dp(14.f), FMargin(0.f)), 0.f, KnobHeight);
	ThrottleKnob->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddToOverlay(Lever, ThrottleKnob, HAlign_Fill, VAlign_Bottom, FMargin(KnobGap));
	ThrottleWords = MakeSizeBox(KnobText, 0.f, KnobHeight);
	ThrottleWords->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddToOverlay(Lever, ThrottleWords, HAlign_Fill, VAlign_Bottom, FMargin(KnobGap));

	TWeakObjectPtr<UWidget> WeakLever(Lever);
	UTldmTouchPad* ThrottlePad = MakeTouchPad();
	ThrottlePad->OnPad = [this, PC, WeakLever](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		// The lever swells slightly while held and bounces when let go.
		ThrottleLift.Target = Event == ETldmPadEvent::Released ? 0.f : 1.f;
		if (Event == ETldmPadEvent::Pressed)
		{
			SetSpringTarget(WeakLever.Get(), FVector2D(1.06f, 1.03f));
			if (PC && PC->GetPlacedExhibit())
			{
				PC->GetPlacedExhibit()->SetAutoPatrol(false); // touching the throttle takes manual control
			}
		}
		else if (Event == ETldmPadEvent::Released)
		{
			SetSpringTarget(WeakLever.Get(), FVector2D(1.f, 1.f));
			KickSpring(WeakLever.Get(), FVector2D(-0.8f, 0.6f));
		}
		// The middle of the knob follows the finger. On release it snaps to the nearest quarter.
		const float FromBottom = static_cast<float>(Size.Y - Local.Y) - KnobGap - KnobHeight * 0.5f;
		SetThrottle(Event == ETldmPadEvent::Released ? FMath::RoundToFloat(ThrottleValue * 4.f) / 4.f : FromBottom / ThrottleTravel);
	};
	AddToOverlay(Lever, ThrottlePad, HAlign_Fill, VAlign_Fill);

	// ---- Helm (right thumb): one ring, one grip ---------------------------------------
	UOverlay* Helm = MakeOverlay();
	AddToOverlay(Helm, MakeLiquidGlass(nullptr, 999.f, FMargin(0.f), ETldmGlassKind::Control, true), HAlign_Fill, VAlign_Fill);
	if (UImage* Ring = MakePicture(TEXT("ui/ring"), HelmSize, TldmColors::White(0.2f)))
	{
		AddToOverlay(Helm, Ring, HAlign_Fill, VAlign_Fill);
	}
	for (float Angle = 0.f; Angle < MaxHelmAngle; Angle += HelmStep)
	{
		if (UImage* Piece = MakePicture(TEXT("ui/arc"), HelmSize, TldmColors::Brass()))
		{
			Piece->SetVisibility(ESlateVisibility::Collapsed);
			AddToOverlay(Helm, Piece, HAlign_Fill, VAlign_Fill);
			HelmArc.Add(Piece);
		}
	}
	UOverlay* Grip = MakeOverlay();
	AddToOverlay(Grip, MakeSizeBox(MakeOutlineBox(TldmColors::Brass(), TldmColors::White(), 999.f, FMargin(0.f), nullptr, 4.f * HelmField), 38.f * HelmField, 38.f * HelmField),
		HAlign_Center, VAlign_Top, FMargin(0.f, HelmField, 0.f, 0.f));
	HelmGrip = Grip;
	AddToOverlay(Helm, Grip, HAlign_Fill, VAlign_Fill);
	HelmAngleText = MakeText(FString(), 23.f, TldmColors::White(), ETldmFont::Title, false, ETextJustify::Center);
	HelmSideText = MakeText(FString(), 12.f, TldmColors::White(), ETldmFont::TextBold, false, ETextJustify::Center);
	UVerticalBox* HelmWords = MakeVBox();
	AddV(HelmWords, HelmAngleText, FMargin(0.f), HAlign_Center);
	AddV(HelmWords, HelmSideText, FMargin(0.f), HAlign_Center);
	AddToOverlay(Helm, HelmWords, HAlign_Center, VAlign_Center);

	TWeakObjectPtr<UWidget> WeakHelm(Helm);
	UTldmTouchPad* HelmPad = MakeTouchPad();
	HelmPad->OnPad = [this, WeakHelm](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		const FVector2D FromCenter = Local - Size * 0.5f;
		const float PointerAngle = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(FromCenter.Y, FromCenter.X)));
		switch (Event)
		{
		case ETldmPadEvent::Pressed:
			SetSpringTarget(WeakHelm.Get(), FVector2D(1.05f, 1.05f));
			bHelmHeld = true;
			HelmGrabAngle = PointerAngle;
			HelmStartAngle = HelmAngle;
			break;
		case ETldmPadEvent::Moved:
			HelmAngle = FMath::Clamp(HelmStartAngle + FMath::FindDeltaAngleDegrees(HelmGrabAngle, PointerAngle), -MaxHelmAngle, MaxHelmAngle);
			break;
		case ETldmPadEvent::Released:
			SetSpringTarget(WeakHelm.Get(), FVector2D(1.f, 1.f));
			KickSpring(WeakHelm.Get(), FVector2D(-0.9f, -0.9f));
			bHelmHeld = false; // springs back to midships in UpdateSimulation
			break;
		}
	};
	AddToOverlay(Helm, HelmPad, HAlign_Fill, VAlign_Fill);

	// ---- The vehicle's actions, between the thumbs ------------------------------------
	CommandActions = MakeVBox();
	CommandActions->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UOverlay* Middle = MakeOverlay();
	Middle->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToOverlay(Middle, CommandActions, HAlign_Center, VAlign_Bottom);

	UHorizontalBox* Row = MakeHBox();
	Row->SetVisibility(ESlateVisibility::Collapsed);
	AddH(Row, MakeSizeBox(Lever, Dp(58.f), ThrottleHeight), FMargin(0.f), false, VAlign_Bottom);
	AddH(Row, Middle, FMargin(0.f), true, VAlign_Bottom);
	AddH(Row, MakeSizeBox(Helm, HelmSize, HelmSize), FMargin(0.f), false, VAlign_Bottom);
	CommandRow = Row;
	CommandSlot = AddToCanvas(Canvas, Row, FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(ScreenEdge, -Dp(16.f), ScreenEdge, 0.f), FVector2D(0.f, 1.f), true);
}

void UTldmARScreen::RebuildCommandActions()
{
	ActionButtons.Reset();
	CommandActions->ClearChildren();
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC ? PC->GetPlacedExhibit() : nullptr;
	if (!Exhibit)
	{
		return;
	}
	TArray<ETldmAction> Actions = Exhibit->GetAvailableActions();
	if (IsRunning())
	{
		Actions.Remove(ETldmAction::Patrol); // no automatic pilot during a mission: the visitor has to steer
	}
	// Two in a row, filled from the bottom, where the thumbs are.
	const int32 Rows = (Actions.Num() + 1) / 2;
	for (int32 RowIndex = Rows - 1; RowIndex >= 0; --RowIndex)
	{
		UHorizontalBox* Row = MakeHBox();
		for (int32 i = RowIndex * 2; i < FMath::Min(RowIndex * 2 + 2, Actions.Num()); ++i)
		{
			AddH(Row, MakeAction(Actions[i], FVector2D(Dp(56.f), Dp(48.f)), Dp(15.f), false), FMargin(i % 2 ? Dp(8.f) : 0.f, 0.f, 0.f, 0.f));
		}
		AddV(CommandActions, Row, FMargin(0.f, 0.f, 0.f, RowIndex > 0 ? Dp(8.f) : 0.f), HAlign_Center);
	}
}

// ---------------------------------------------------------------------------
// Level switch and tools
// ---------------------------------------------------------------------------

namespace
{
	// One tab per level. Every level is open; Command is only dimmed until there is a model to drive.
	struct FModeItem { const TCHAR* Icon; const TCHAR* Label; ETldmARMode Mode; };
	const FModeItem ModeItems[] = {
		{ TEXT("explore"), TEXT("Explore"), ETldmARMode::Explore },
		{ TEXT("search"),  TEXT("Discover"), ETldmARMode::Discover },
		{ TEXT("operate"), TEXT("Command"), ETldmARMode::Operate },
	};
	constexpr int32 ModeCount = UE_ARRAY_COUNT(ModeItems);

	int32 IndexOfMode(ETldmARMode Mode)
	{
		for (int32 i = 0; i < ModeCount; ++i)
		{
			if (ModeItems[i].Mode == Mode) { return i; }
		}
		return 0;
	}
}

void UTldmARScreen::BuildModeSwitch(UCanvasPanel* Canvas)
{
	// Same bar as the one on the main pages: one touch surface, and a pill that lifts into a lens.
	ModeLens.Count = ModeCount;
	UHorizontalBox* Row = MakeHBox();
	for (const FModeItem& Item : ModeItems)
	{
		UImage* Icon = nullptr;
		UTextBlock* Label = nullptr;
		UWidget* Content = MakeStackedLabel(Item.Icon, Item.Label, 13.f, Dp(23.f), TldmColors::White(), &Icon, &Label); // coloured in TickModeSwitch
		UBorder* Fill = MakeBox(FLinearColor::White, 999.f, FMargin(0.f));
		Fill->SetBrushColor(TldmColors::Clear());
		Fill->SetHorizontalAlignment(HAlign_Center); // before the content: a border hands these to its slot when it is filled
		Fill->SetVerticalAlignment(VAlign_Center);
		Fill->SetContent(Content);
		AddH(Row, Fill, FMargin(BarInset), true, VAlign_Fill);
		ModeFills.Add(Fill);
		ModeIcons.Add(Icon);
		ModeLabels.Add(Label);
	}
	ModeGlass = MakeLiquidGlass(Row, 999.f, FMargin(0.f), ETldmGlassKind::Control, true);
	AddLensTop(ModeGlass);
	SetSpringFeel(ModeGlass, 305.f, 21.f); // same small bounce as the navigation bar

	UTldmTouchPad* Pad = MakeTouchPad();
	Pad->OnPad = [this](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size) { HandleModePad(Event, Local, Size); };

	UOverlay* Stack = MakeOverlay();
	AddToOverlay(Stack, ModeGlass, HAlign_Fill, VAlign_Fill);
	AddToOverlay(Stack, Pad, HAlign_Fill, VAlign_Fill);
	Stack->SetVisibility(ESlateVisibility::Collapsed); // shown by RefreshFoot
	ModeStack = Stack;
	AddToCanvas(Canvas, Stack, FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(ScreenEdge, -BarBottom, Dp(76.f), LevelBarHeight), FVector2D(0.f, 1.f));
}

void UTldmARScreen::HandleModePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
{
	FVector2D Scale, Offset;
	TldmGlass::Lean(Local, Size, Scale, Offset);
	switch (Event)
	{
	case ETldmPadEvent::Pressed:
		ModeLens.Press(Local, Size);
		SetSpringTarget(ModeGlass, Scale, Offset);
		break;
	case ETldmPadEvent::Moved:
		ModeLens.Move(Local, Size);
		SetSpringTarget(ModeGlass, Scale, Offset);
		break;
	case ETldmPadEvent::Released:
	{
		const int32 Chosen = ModeLens.Release(Local, Size);
		SetSpringTarget(ModeGlass, FVector2D(1.f, 1.f));
		if (ATldmPlayerController* PC = GetAppController())
		{
			if (PC->GetMode() != ModeItems[Chosen].Mode)
			{
				PC->SetMode(ModeItems[Chosen].Mode);
			}
			ModeLens.Select(IndexOfMode(PC->GetMode())); // Command can refuse while there is no model to drive
		}
		break;
	}
	}
}

void UTldmARScreen::TickModeSwitch(float DeltaTime)
{
	ATldmPlayerController* PC = GetAppController();
	if (!ModeGlass || !PC)
	{
		return;
	}
	if (!ModeLens.bPressed && ModeLens.Index != IndexOfMode(PC->GetMode()))
	{
		ModeLens.Select(IndexOfMode(PC->GetMode()));
	}
	ModeLens.SetWidth(static_cast<float>(ModeGlass->GetCachedGeometry().GetLocalSize().X));
	ModeLens.Tick(DeltaTime);
	if (FTldmGlassPiece* Piece = FindGlass(ModeGlass))
	{
		Piece->Lens = ModeLens.GetRect(LevelBarHeight, BarInset, BarInset);
		Piece->LensLift = ModeLens.Lift.Value;
		Piece->LensTint = TldmColors::Brass();
		Piece->Glow = ModeLens.Glow;
		Piece->Touch = ModeLens.Touch;
	}
	// The lifted lens is clear, so its label is white for as long.
	const FLinearColor Chosen = FMath::Lerp(TldmColors::OnBrass(), TldmColors::White(), FMath::Clamp(ModeLens.Lift.Value, 0.f, 1.f));
	for (int32 i = 0; i < ModeLabels.Num(); ++i)
	{
		const bool bActive = (i == ModeLens.Index);
		const FLinearColor Color = bActive ? Chosen : TldmColors::White();
		ModeLabels[i]->SetColorAndOpacity(FSlateColor(Color));
		if (ModeIcons[i]) { ModeIcons[i]->SetColorAndOpacity(Color); }
		ModeFills[i]->SetBrushColor(bActive && !CardGlass ? TldmColors::Brass() : TldmColors::Clear());
	}
}

void UTldmARScreen::SetToolsOpen(bool bOpen)
{
	if (bToolsOpen == bOpen)
	{
		return;
	}
	bToolsOpen = bOpen;
	ATldmPlayerController* PC = GetAppController();
	if (bOpen && PC && PC->GetMode() == ETldmARMode::Explore)
	{
		PC->ClearHotspot(); // the tools and the card would cover each other
	}
	RebuildTools();
	// The button answers with the same bounce as every other one, although it has just been replaced.
	if (UPanelWidget* Holder = Cast<UPanelWidget>(ToolsButton->GetChildAt(0)))
	{
		SetSpringFeel(Holder, 420.f, 16.f);
		SnapSpring(Holder, FVector2D(1.12f, 1.12f), FVector2D::ZeroVector);
		SetSpringTarget(Holder, FVector2D(1.f, 1.f));
	}
}

void UTldmARScreen::RebuildTools()
{
	ATldmPlayerController* PC = GetAppController();
	if (!PC || !ToolsButton || !ToolsColumn)
	{
		return;
	}
	ToolsButton->ClearChildren();
	UButton* Button = MakeButton(MakeLabel(bToolsOpen ? TEXT("close") : TEXT("tools"), FString(), 0.f, bToolsOpen ? TldmColors::Navy() : TldmColors::White(), Dp(26.f)),
		TldmColors::Clear(), 999.f, FMargin(0.f), [this]() { SetToolsOpen(!bToolsOpen); });
	UWidget* Disc = MakeLiquidGlass(Button, 999.f, FMargin(0.f), ETldmGlassKind::Control, !bToolsOpen, bToolsOpen ? TldmColors::LitGlass() : TldmColors::Clear());
	AddToOverlay(ToolsButton, MakeSizeBox(MakeLiquid(Disc, Button), LevelBarHeight, LevelBarHeight), HAlign_Fill, VAlign_Fill);

	if (!bToolsOpen)
	{
		return; // the column keeps its buttons while it is hidden
	}
	ToolsColumn->ClearChildren();
	const FVector2D Cell(LevelBarHeight, ToolCell);
	const TArray<FToolDrop> Before = MoveTemp(ToolDrops);
	ToolDrops.Reset();
	UVerticalBox* Column = MakeVBox();
	AddTool(Column, MakeTool(PC->IsCameraOn() ? TEXT("camera") : TEXT("camera_off"), TEXT("Camera"), Cell, 999.f, PC->IsCameraOn(), true,
		[this, PC]() { SetToolsOpen(false); PC->ToggleCamera(); }));
	AddTool(Column, MakeTool(TEXT("palette"), TEXT("Skin"), Cell, 999.f, false, true,
		[this, PC]() { SetToolsOpen(false); PC->ClearHotspot(); bSkinsOpen = true; }));
	AddTool(Column, MakeTool(TEXT("reset"), TEXT("Reset"), Cell, 999.f, false, true,
		[this, PC]() { SetToolsOpen(false); PC->ResetView(); }));
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();
	if (Exhibit && PC->IsInspectMode()) // in Command they stand beside the helm
	{
		ActionButtons.Reset();
		for (const ETldmAction Action : Exhibit->GetAvailableActions())
		{
			if (Action != ETldmAction::Patrol) // driving, so only in Command
			{
				AddTool(Column, MakeAction(Action, Cell, 999.f, true));
			}
		}
	}
	AddToOverlay(ToolsColumn, Column, HAlign_Fill, VAlign_Fill);

	// All start inside the Tools button. If they were still running back, they turn round where they are.
	const bool bStillOut = ToolsGlass.IsValid() && ToolsGlass->IsVisible() && Before.Num() == ToolDrops.Num();
	const FVector2D Home = FindToolsHome();
	for (int32 i = 0; i < ToolDrops.Num(); ++i)
	{
		FToolDrop& Drop = ToolDrops[i];
		if (bStillOut && !Before[i].bGone)
		{
			Drop.X = Before[i].X;
			Drop.Y = Before[i].Y;
			Drop.Size = Before[i].Size;
			continue;
		}
		Drop.X.Snap(static_cast<float>(Home.X));
		Drop.Y.Snap(static_cast<float>(Home.Y));
		Drop.Size.Snap(0.8f);
	}
}

bool UTldmARScreen::CloseTopPanel()
{
	if (!bToolsOpen && !bSkinsOpen)
	{
		return false;
	}
	bSkinsOpen = false;
	SetToolsOpen(false);
	return true;
}

// ---------------------------------------------------------------------------
// What belongs on the screen now
// ---------------------------------------------------------------------------

bool UTldmARScreen::IsRunning() const
{
	const ATldmPlayerController* PC = GetAppController();
	return PC && PC->GetMissionRun().IsRunning();
}

bool UTldmARScreen::IsQuestionOpen() const
{
	const ATldmPlayerController* PC = GetAppController();
	return PC && PC->GetMode() == ETldmARMode::Discover && PC->GetSelectedHotspot() != INDEX_NONE;
}

UTldmARScreen::ESheet UTldmARScreen::GetSheet() const
{
	const ATldmPlayerController* PC = GetAppController();
	if (!PC || IsRunning())
	{
		return ESheet::None;
	}
	if (!PC->HasPlacedExhibit())
	{
		if (!PC->IsCameraOn())
		{
			return ESheet::None;
		}
		const ATldmARManager* AR = PC->GetARManager();
		if (AR && AR->GetTracking() == ETldmTracking::Unsupported)
		{
			return ESheet::Unsupported;
		}
		return SinceSurface < SurfaceMemory ? ESheet::Ready : ESheet::Scan;
	}
	if (PC->IsDriftPromptVisible())
	{
		return ESheet::Drift;
	}
	if (bSkinsOpen)
	{
		return ESheet::Skins;
	}
	if (bToolsOpen || PC->GetSelectedHotspot() != INDEX_NONE)
	{
		return ESheet::None;
	}
	switch (PC->GetMode())
	{
	case ETldmARMode::Explore:
		return PC->IsExploreJustDone() ? ESheet::ExploreDone : ESheet::None;
	case ETldmARMode::Discover:
		return PC->GetDiscoverStage() == ETldmDiscoverStage::Idle ? ESheet::DiscoverStart
			: PC->GetDiscoverStage() == ETldmDiscoverStage::Finished ? ESheet::RoundDone : ESheet::None;
	case ETldmARMode::Operate:
		switch (PC->GetMissionRun().GetState())
		{
		case ETldmMissionState::Succeeded: return ESheet::Won;
		case ETldmMissionState::Failed:    return ESheet::Lost;
		default:                           return PC->HasMission() && !bFreeDrive ? ESheet::Briefing : ESheet::None;
		}
	}
	return ESheet::None;
}

bool UTldmARScreen::IsFootShown(ESheet Sheet) const
{
	const ATldmPlayerController* PC = GetAppController();
	const bool bRoom = Sheet == ESheet::None || Sheet == ESheet::ExploreDone || Sheet == ESheet::DiscoverStart || Sheet == ESheet::Briefing;
	return PC && PC->HasPlacedExhibit() && bRoom && !IsRunning() && !IsQuestionOpen();
}

void UTldmARScreen::OnModeChanged()
{
	ATldmPlayerController* PC = GetAppController();
	if (!PC || !CommandActions)
	{
		return;
	}
	if (PC->GetMode() != LastMode)
	{
		LastMode = PC->GetMode();
		bFreeDrive = false;
		bSkinsOpen = false;
	}
	bToolsOpen = false;
	RebuildTools();
	if (PC->GetMode() == ETldmARMode::Operate)
	{
		SetThrottle(0.f);
		HelmAngle = 0.f;
		RebuildCommandActions();
	}
	TopKey.Reset();
	SheetKey.Reset();
}

// ---------------------------------------------------------------------------
// Top line, tip, foot
// ---------------------------------------------------------------------------

void UTldmARScreen::RefreshTop(ESheet Sheet)
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	if (!Exhibit || !Progress)
	{
		return;
	}
	const bool bDriving = PC->GetMode() == ETldmARMode::Operate && Sheet == ESheet::None && PC->HasPlacedExhibit();
	const FTldmMissionRun& Run = PC->GetMissionRun();

	// ---- What to do now ----
	FString Task;
	int32 Done = 0;
	int32 Total = 0;
	bool bPoints = true;
	switch (Sheet)
	{
	case ESheet::Scan:        Task = TEXT("Looking for a surface"); bPoints = false; break;
	case ESheet::Ready:       Task = TEXT("Surface found"); bPoints = false; break;
	case ESheet::Unsupported: Task = TEXT("No AR on this phone"); bPoints = false; break;
	case ESheet::Drift:       Task = FString::Printf(TEXT("%s is off the table"), *Capital(Exhibit->GetWord())); break;
	case ESheet::Skins:       Task = Exhibit->GetShortName(); break;
	case ESheet::Won:
	case ESheet::Lost:        Task = Exhibit->Mission.Title; break;
	default:
		if (PC->GetMode() == ETldmARMode::Explore)
		{
			Total = Exhibit->Hotspots.Num();
			Done = FMath::Min(Progress->GetReadCount(Exhibit->Id), Total);
			Task = Done >= Total ? TEXT("All parts read") : TEXT("Tap a gold pin");
		}
		else if (PC->GetMode() == ETldmARMode::Discover)
		{
			const int32 Target = PC->GetDiscoverTarget();
			const bool bFinding = PC->GetDiscoverStage() == ETldmDiscoverStage::Finding;
			Task = TEXT("Discover");
			if (Exhibit->Hotspots.IsValidIndex(Target))
			{
				// While finding, the prompt below names the part, so this line only counts.
				Task = bFinding ? FString::Printf(TEXT("Part %d of %d"), PC->GetDiscoverStep() + 1, PC->GetDiscoverCount()) : Exhibit->Hotspots[Target].Title;
			}
			if (PC->GetDiscoverStage() != ETldmDiscoverStage::Idle)
			{
				Total = PC->GetDiscoverCount();
				Done = PC->GetDiscoverStep() + (!bFinding && Sheet == ESheet::None && QuizChoice != INDEX_NONE ? 1 : 0);
			}
		}
		else
		{
			Task = TEXT("Command");
		}
		break;
	}

	const int32 Points = Progress->GetExhibitPoints(Exhibit->Id);
	const FString Key = Run.IsRunning() ? FString::Printf(TEXT("run|%d"), Run.GetStepIndex())
		: bDriving ? FString(TEXT("free")) : FString::Printf(TEXT("%s|%d|%d|%d|%d"), *Task, Done, Total, Points, bPoints ? 1 : 0);
	if (Key == TopKey)
	{
		return;
	}
	TopKey = Key;
	TopArea->ClearChildren();
	HudStep = nullptr;
	HudStats = nullptr;
	HudTime = nullptr;

	auto MakeTextButton = [this](const FString& Label, float Width, float Height, float Radius, const FLinearColor& Tint, const FLinearColor& Ink, TFunction<void()> OnClick)
	{
		UButton* Button = MakeButton(MakeLabel(FString(), Label, 15.f, Ink), TldmColors::Clear(), Radius, FMargin(0.f), MoveTemp(OnClick));
		return MakeSizeBox(MakeLiquid(MakeLiquidGlass(Button, Radius, FMargin(0.f), ETldmGlassKind::Control, Tint.A <= 0.f, Tint), Button, FMargin(0.f, Dp((48.f - Height) * 0.5f))), Dp(Width), Dp(48.f));
	};

	// ---- Mission ----
	if (Run.IsRunning())
	{
		HudStep = MakeText(FString(), 15.5f, TldmColors::White(), ETldmFont::TextBold);
		HudStats = MakeText(FString(), 12.5f, TldmColors::GlassMute(), ETldmFont::Text, false);
		HudTime = MakeText(FString(), 25.f, TldmColors::White(), ETldmFont::Title, false, ETextJustify::Right);
		UVerticalBox* Words = MakeVBox();
		AddV(Words, HudStep);
		AddV(Words, HudStats);
		UHorizontalBox* Line = MakeHBox();
		AddH(Line, Words, FMargin(0.f, Dp(6.f), 0.f, Dp(4.f)), true);
		AddH(Line, HudTime, FMargin(Dp(8.f), 0.f));
		AddH(Line, MakeTextButton(TEXT("Stop"), 58.f, 38.f, Dp(14.f), TldmColors::Clear(), TldmColors::White(), [PC]() { PC->StopMission(); }));
		UVerticalBox* Body = MakeVBox();
		AddV(Body, Line);
		AddV(Body, MakeTicks(Run.GetStepIndex(), Run.GetStepCount(), TldmColors::Brass(), TldmColors::White(0.28f)), FMargin(0.f, Dp(1.f), Dp(10.f), 0.f));
		AddToOverlay(TopArea, MakeLiquidGlass(Body, Dp(20.f), FMargin(Dp(16.f), Dp(2.f), Dp(6.f), Dp(8.f)), ETldmGlassKind::Panel, true), HAlign_Fill, VAlign_Top);
		return;
	}

	UHorizontalBox* Bar = MakeHBox();
	AddH(Bar, MakeRound(TEXT("back"), [PC]() { PC->GoBack(); }), FMargin(-Dp(3.f), 0.f, Dp(4.f), 0.f));
	auto AddPill = [this, Bar](UWidget* Content, bool bFill)
	{
		UOverlay* Middle = MakeOverlay();
		AddToOverlay(Middle, Content, HAlign_Fill, VAlign_Center);
		AddH(Bar, MakeSizeBox(MakeLiquidGlass(Middle, 999.f, FMargin(Dp(14.f), 0.f), ETldmGlassKind::Control, true), 0.f, Dp(42.f)),
			FMargin(bFill ? 0.f : Dp(8.f), 0.f, 0.f, 0.f), bFill);
	};
	if (bDriving)
	{
		HudStats = MakeText(FString(), 12.5f, TldmColors::GlassMute(), ETldmFont::Text, false);
		UVerticalBox* Words = MakeVBox();
		AddV(Words, MakeText(TEXT("Free drive"), 15.f, TldmColors::White(), ETldmFont::TextBold, false));
		AddV(Words, HudStats);
		AddPill(Words, true);
		if (PC->HasMission())
		{
			AddH(Bar, MakeTextButton(TEXT("Start mission"), 122.f, 42.f, 999.f, TldmColors::BrassGlass(), TldmColors::OnBrass(), [PC]() { PC->StartMission(); }),
				FMargin(Dp(8.f), 0.f, 0.f, 0.f));
		}
	}
	else
	{
		UHorizontalBox* Words = MakeHBox();
		// A long part name takes two lines. They are set smaller and closer, so they fit the pill.
		const bool bLong = bPoints && Task.Len() > (Total > 0 ? 12 : 16);
		UTextBlock* TaskText = MakeText(Task, bLong ? 13.f : 15.f, TldmColors::White(), ETldmFont::TextBold);
		if (bLong) { TaskText->SetLineHeightPercentage(0.85f); }
		AddH(Words, TaskText, FMargin(0.f), true);
		if (Total > 0)
		{
			AddH(Words, MakeSizeBox(MakeTicks(Done, Total, TldmColors::Brass(), TldmColors::White(0.28f)), Dp(Task.Len() > 7 ? 48.f : 84.f), 0.f), FMargin(Dp(8.f), 0.f, 0.f, 0.f));
		}
		AddPill(Words, true);
		if (bPoints)
		{
			AddPill(MakeText(FString::Printf(TEXT("%s pts"), *FText::AsNumber(Points).ToString()), 18.f, TldmColors::White(), ETldmFont::Title, false), false);
		}
	}
	AddToOverlay(TopArea, Bar, HAlign_Fill, VAlign_Top);
}

void UTldmARScreen::RefreshPrompt(ESheet Sheet, float DeltaTime)
{
	const ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC->GetSelectedExhibit();
	const bool bFinding = PC->GetMode() == ETldmARMode::Discover && PC->GetDiscoverStage() == ETldmDiscoverStage::Finding;
	const int32 Target = PC->GetDiscoverTarget();
	if (!bFinding)
	{
		PromptStep = INDEX_NONE;
	}
	const bool bShow = bFinding && Sheet == ESheet::None && !bToolsOpen && PC->HasPlacedExhibit() && Exhibit && Exhibit->Hotspots.IsValidIndex(Target);
	ShowPanel(Prompt, bShow, ESlateVisibility::HitTestInvisible);
	if (!bShow)
	{
		return;
	}

	const FString Tip = PC->GetDiscoverTip();
	const FString Text = Tip.IsEmpty() ? FString::Printf(TEXT("Tap it on the %s"), Exhibit->GetWord()) : Tip;
	const FVector2D Full(1.f, 1.f);
	PromptAge += DeltaTime;
	if (PC->GetDiscoverStep() != PromptStep)
	{
		// A new part: the prompt comes in lower and larger, right above the vehicle, and moves up once it has been read.
		PromptStep = PC->GetDiscoverStep();
		PromptAge = 0.f;
		bPromptSettled = false;
		PromptTitle->SetText(FText::FromString(FString::Printf(TEXT("Find the %s"), *Exhibit->Hotspots[Target].Title)));
		PromptText->SetText(FText::FromString(Text));
		const FVector2D Low(0.f, Dp(96.f));
		SetSpringFeel(Prompt, 322.f, 20.f);
		SnapSpring(Prompt, FVector2D(0.7f, 0.7f), Low);
		SetSpringTarget(Prompt, FVector2D(1.03f, 1.03f), Low); // still clear of the screen edges
		return;
	}
	const bool bNewTip = !PromptText->GetText().ToString().Equals(Text);
	if (bNewTip)
	{
		PromptText->SetText(FText::FromString(Text));
	}
	if (!bPromptSettled && (bNewTip || PromptAge > 1.6f))
	{
		bPromptSettled = true;
		SetSpringFeel(Prompt, 160.f, 19.f);
		SetSpringTarget(Prompt, Full);
	}
	else if (bNewTip || PromptAge > 9.f)
	{
		// A tip, or a visitor who has not found anything for a while: a small bounce draws the eye back.
		PromptAge = 0.f;
		SetSpringFeel(Prompt, 420.f, 16.f);
		SetSpringTarget(Prompt, Full);
		KickSpring(Prompt, FVector2D(0.9f, 0.9f));
	}
}

void UTldmARScreen::RefreshTip()
{
	ATldmPlayerController* PC = GetAppController();
	FString Tip;
	PC->GetActiveToast(Tip);
	if (Prompt->IsVisible() && !bPromptSettled)
	{
		SkippedTip = Tip; // the large prompt stands where the tip would be, and says more
	}
	if (Tip == SkippedTip)
	{
		Tip.Empty();
	}
	else
	{
		SkippedTip.Empty();
	}
	TipSlot->SetOffsets(FMargin(ScreenEdge, Dp(IsRunning() ? 100.f : 58.f), ScreenEdge, 0.f));
	if (Tip != LastTip)
	{
		LastTip = Tip;
		if (!Tip.IsEmpty()) { TipText->SetText(FText::FromString(Tip)); }
		ShowPanel(TipBox, !Tip.IsEmpty(), ESlateVisibility::HitTestInvisible);
	}
}

void UTldmARScreen::RefreshFoot(ESheet Sheet)
{
	ATldmPlayerController* PC = GetAppController();
	const bool bFoot = IsFootShown(Sheet);
	const bool bRunning = IsRunning();
	ShowPanel(ModeStack, bFoot, ESlateVisibility::SelfHitTestInvisible);
	ShowPanel(ToolsButton, bFoot, ESlateVisibility::SelfHitTestInvisible);
	SetToolsShown(bFoot && bToolsOpen);
	ShowPanel(SkipButton, bFoot && !bToolsOpen && PC->GetMode() == ETldmARMode::Discover && PC->GetDiscoverStage() == ETldmDiscoverStage::Finding,
		ESlateVisibility::SelfHitTestInvisible);

	const bool bCommand = PC->GetMode() == ETldmARMode::Operate && PC->HasPlacedExhibit() && Sheet == ESheet::None && !bToolsOpen;
	CommandSlot->SetOffsets(FMargin(ScreenEdge, -(bRunning ? Dp(16.f) : AboveBar), ScreenEdge, 0.f));
	ShowPanel(CommandRow, bCommand, ESlateVisibility::SelfHitTestInvisible);
	if (!bCommand)
	{
		bHelmHeld = false;
	}

	CardSlot->SetOffsets(FMargin(ScreenEdge, -(PC->GetMode() == ETldmARMode::Discover ? LowGap : AboveBar), ScreenEdge, 0.f));
	SheetSlot->SetOffsets(FMargin(ScreenEdge, -(bFoot ? AboveBar : LowGap), ScreenEdge, 0.f));
}

// ---------------------------------------------------------------------------
// Sheet
// ---------------------------------------------------------------------------

UWidget* UTldmARScreen::MakeSkinPicker()
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC->GetSelectedExhibit();
	const UTldmProgressSubsystem* Progress = PC->GetProgress();
	const FTldmSkin* Selected = Progress->GetSelectedSkin(Exhibit->Id);

	UHorizontalBox* Head = MakeHBox();
	AddH(Head, MakeSheetTitle(TEXT("Choose a skin")), FMargin(0.f), true);
	AddH(Head, MakeRound(TEXT("close"), [this]() { bSkinsOpen = false; }));

	UHorizontalBox* Row = MakeHBox();
	for (const FTldmSkin& Skin : Progress->GetSkins())
	{
		const bool bChosen = Selected && Selected->Id == Skin.Id;
		const bool bUnlocked = Progress->IsSkinUnlocked(Exhibit->Id, Skin);
		UOverlay* Frame = MakeOverlay();
		// The chosen one is a plain light tile, because only a filled box fades together with its outline.
		AddToOverlay(Frame, bChosen ? MakeOutlineBox(TldmColors::Hex(0xDDE4E9), TldmColors::Brass(), Dp(12.f), FMargin(0.f), nullptr, Dp(3.f))
			: MakeLiquidGlass(nullptr, Dp(12.f), FMargin(0.f), ETldmGlassKind::Control, true), HAlign_Fill, VAlign_Fill);
		if (UImage* Picture = MakePicture(FString::Printf(TEXT("vehicles/%s_%s_above"), *Exhibit->Id, *Skin.Id), Dp(76.f),
			bUnlocked ? FLinearColor::White : FLinearColor(0.6f, 0.65f, 0.7f, 0.5f)))
		{
			AddToOverlay(Frame, Picture, HAlign_Center, VAlign_Center);
		}
		// The names stand four in a row, so the longest one is cut to its last word.
		FString Name = Skin.Name;
		if (Name.Len() > 11)
		{
			Name.Split(TEXT(" "), nullptr, &Name, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		}
		const FString State = bChosen ? FString(TEXT("In use")) : bUnlocked ? FString(TEXT("Ready")) : FText::AsNumber(Skin.Points).ToString() + TEXT(" pts");
		UVerticalBox* Cell = MakeVBox();
		AddV(Cell, MakeSizeBox(Frame, 0.f, Dp(56.f)));
		AddV(Cell, MakeText(Name, 12.f, TldmColors::White(), ETldmFont::TextBold, false, ETextJustify::Center), FMargin(0.f, Dp(5.f), 0.f, 0.f), HAlign_Center);
		AddV(Cell, MakeText(State, 12.f, TldmColors::GlassMute(), ETldmFont::Text, false, ETextJustify::Center), FMargin(0.f), HAlign_Center);
		const FTldmSkin Choice = Skin;
		AddH(Row, MakeButton(Cell, TldmColors::Clear(), Dp(12.f), FMargin(Dp(3.f), 0.f),
			[PC, Choice, bUnlocked]()
			{
				if (bUnlocked)
				{
					PC->SelectSkin(Choice.Id);
					return;
				}
				const int32 ToGo = Choice.Points - PC->GetProgress()->GetExhibitPoints(PC->GetSelectedExhibit()->Id);
				PC->ShowToast(FString::Printf(TEXT("%s more points unlock %s"), *FText::AsNumber(ToGo).ToString(), *Choice.Name));
			}), FMargin(0.f), true, VAlign_Top);
	}
	UVerticalBox* Body = MakeVBox();
	AddV(Body, Head, FMargin(0.f, 0.f, 0.f, Dp(6.f)));
	AddV(Body, Row, FMargin(-Dp(6.f), 0.f));
	return Body;
}

void UTldmARScreen::RefreshSkins(ESheet Sheet)
{
	const FTldmSkin* Skin = GetAppController()->GetSelectedSkin();
	const FString Key = Skin ? Skin->Id : FString();
	const bool bShow = Sheet == ESheet::Skins;
	const bool bOpening = bShow && !SkinsMorph.bOpen;
	if (bShow && (bOpening || Key != SkinsKey))
	{
		SkinsKey = Key;
		SkinsPanel->ClearChildren();
		UWidget* Picker = MakeSkinPicker();
		AddToOverlay(SkinsPanel, SkinsMorph.Glass.IsValid() ? MakeBox(TldmColors::Clear(), 0.f, FMargin(Dp(16.f)), Picker)
			: MakeLiquidGlass(Picker, CardRadius, FMargin(Dp(16.f)), ETldmGlassKind::Panel, true), HAlign_Fill, VAlign_Fill);
	}
	SetMorphOpen(SkinsMorph, bShow);

	if (bOpening && SkinsMorph.Glass.IsValid() && ToolsGlass.IsValid() && ToolsGlass->IsVisible() && ToolDrops.IsValidIndex(SkinTool))
	{
		// The Skin button itself becomes the picker. The other tools run back into the Tools button.
		FToolDrop& Drop = ToolDrops[SkinTool];
		SkinsMorph.X.Snap(Drop.X.Value);
		SkinsMorph.Y.Snap(Drop.Y.Value);
		SkinsMorph.HalfX.Snap(ToolHalf * Drop.Size.Value);
		SkinsMorph.HalfY.Snap(ToolHalf * Drop.Size.Value);
		SkinsMorph.bTookOver = true;
		Drop.bGone = true;
	}
}

void UTldmARScreen::RefreshSheet(ESheet Sheet)
{
	if (Sheet == ESheet::Skins)
	{
		Sheet = ESheet::None; // has a panel of its own, see RefreshSkins
	}
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	if (!Exhibit || !Progress)
	{
		return;
	}
	const ATldmARManager* AR = PC->GetARManager();
	const bool bLost = AR && AR->GetTracking() == ETldmTracking::Limited;
	const FString Key = FString::Printf(TEXT("%d|%d"), static_cast<int32>(Sheet), Sheet == ESheet::Scan && bLost ? 1 : 0);
	if (Key == SheetKey)
	{
		return;
	}
	SheetKey = Key;
	if (Sheet != ShownSheet)
	{
		ShownSheet = Sheet;
		SheetArea->SetVisibility(ESlateVisibility::Collapsed); // so the new one comes in with its small pop
	}
	SheetArea->ClearChildren();
	if (Sheet == ESheet::None)
	{
		return;
	}

	UVerticalBox* Body = MakeVBox();
	auto Say = [this, Body](const FString& Title, const FString& Text)
	{
		AddV(Body, MakeSheetTitle(Title));
		if (!Text.IsEmpty())
		{
			AddV(Body, MakeSheetText(Text), FMargin(0.f, Dp(4.f), 0.f, 0.f));
		}
	};
	auto Act = [this, Body](UWidget* Buttons) { AddV(Body, Buttons, FMargin(0.f, Dp(12.f), 0.f, 0.f)); };
	auto Stats = [this, Body](const TArray<FStat>& Values) { AddV(Body, MakeStats(Values), FMargin(0.f, Dp(10.f), 0.f, Dp(2.f))); };
	auto Prize = [this, Body]()
	{
		if (UWidget* Row = MakePrize())
		{
			AddV(Body, Row, FMargin(0.f, Dp(12.f), 0.f, Dp(2.f)));
		}
	};
	const TCHAR* Word = Exhibit->GetWord();
	const FTldmMissionRun& Run = PC->GetMissionRun();

	switch (Sheet)
	{
	case ESheet::Scan:
		if (bLost)
		{
			Say(TEXT("Move more slowly"), TEXT("The phone lost track of the room. Point it at a surface with more light and detail."));
		}
		else
		{
			Say(TEXT("Move the phone slowly"), FString::Printf(TEXT("Point it at a table or floor. The ring turns gold when the %s can go there."), Word));
		}
		Act(MakeSheetButton(FString::Printf(TEXT("Use the virtual %s instead"), SceneName(Exhibit)), false, [PC]() { PC->ToggleCamera(); }));
		break;

	case ESheet::Ready:
		Say(FString::Printf(TEXT("Place the %s here?"), Word), TEXT("Move the phone to aim the ring somewhere else."));
		Act(MakePair(MakeSheetButton(FString::Printf(TEXT("Place the %s"), Word), true, [PC]() { PC->PlaceAtRing(); }),
			MakeSheetButton(FString::Printf(TEXT("Virtual %s"), SceneName(Exhibit)), false, [PC]() { PC->ToggleCamera(); })));
		break;

	case ESheet::Unsupported:
		Say(TEXT("AR is not available"), FString::Printf(TEXT("This phone could not start ARCore. The virtual %s works without it."), SceneName(Exhibit)));
		Act(MakeSheetButton(FString::Printf(TEXT("Use the virtual %s"), SceneName(Exhibit)), true, [PC]() { PC->ToggleCamera(); }));
		break;

	case ESheet::Drift:
		Say(FString::Printf(TEXT("The %s has drifted"), Word), TEXT("Place it again, or keep it where it is now."));
		Act(MakePair(MakeSheetButton(TEXT("Place it again"), true, [PC]() { PC->AcceptDriftReset(); }),
			MakeSheetButton(TEXT("Keep it here"), false, [PC]() { PC->DismissDriftPrompt(); })));
		break;

	case ESheet::ExploreDone:
		Say(FString::Printf(TEXT("You have read all %d parts"), Exhibit->Hotspots.Num()), TEXT("Next, find them from memory and earn points."));
		Act(MakePair(MakeSheetButton(TEXT("Go to Discover"), true, [PC]() { PC->SetMode(ETldmARMode::Discover); }),
			MakeSheetButton(TEXT("Stay here"), false, [PC]() { PC->DismissExploreDone(); })));
		break;

	case ESheet::DiscoverStart:
	{
		const FTldmQuiz Quiz = Exhibit->Hotspots.Num() > 0 ? Exhibit->Hotspots[0].Quiz : FTldmQuiz();
		Say(FString::Printf(TEXT("Find %d parts from memory"), Exhibit->Hotspots.Num()),
			FString::Printf(TEXT("The app names a part. Tap it on the %s, then answer one question."), Word));
		Stats({ { FString::Printf(TEXT("%d pts"), Quiz.FindPoints), TEXT("First-try find") }, { FString::Printf(TEXT("%d pts"), Quiz.Points), TEXT("Right answer") } });
		Act(MakeSheetButton(TEXT("Start"), true, [PC]() { PC->StartDiscoverRound(); }));
		break;
	}

	case ESheet::RoundDone:
		Say(TEXT("Round complete"), FString());
		Stats({ { FString::Printf(TEXT("+%d"), PC->GetRoundPoints()), TEXT("Points") },
			{ FString::Printf(TEXT("%d of %d"), PC->GetRoundFound(), PC->GetDiscoverCount()), TEXT("First-try finds") },
			{ FString::Printf(TEXT("%d of %d"), PC->GetRoundCorrect(), PC->GetDiscoverCount()), TEXT("Right answers") } });
		Prize();
		Act(MakePair(MakeSheetButton(TEXT("Take command"), true, [PC]() { PC->SetMode(ETldmARMode::Operate); }),
			MakeSheetButton(TEXT("Play again"), false, [PC]() { PC->StartDiscoverRound(); })));
		break;

	case ESheet::Briefing:
	{
		const int32 Best = Progress->GetBestMissionScore(Exhibit->Id);
		Say(Exhibit->Mission.Title, Exhibit->Mission.Goal);
		Stats({ { FormatClock(Exhibit->Mission.TimeLimit), TEXT("Time limit") }, { FString::Printf(TEXT("%d pts"), Exhibit->Mission.GetMaxScore()), TEXT("For a fast run") },
			{ Best > 0 ? FString::FromInt(Best) : FString(TEXT("None")), TEXT("Your best") } });
		Act(MakePair(MakeSheetButton(TEXT("Start mission"), true, [PC]() { PC->StartMission(); }),
			MakeSheetButton(TEXT("Drive freely"), false, [this]() { bFreeDrive = true; })));
		break;
	}

	case ESheet::Won:
	{
		const int32 Award = PC->GetLastMissionAward();
		Say(TEXT("Mission complete"), FString());
		Stats({ { Award > 0 ? FString::Printf(TEXT("+%d"), Award) : FString::FromInt(Run.GetScore()), Award > 0 ? TEXT("Points, new best")
				: *FString::Printf(TEXT("Points, your best is %d"), Progress->GetBestMissionScore(Exhibit->Id)) },
			{ FormatClock(Run.GetTimeLeft()), TEXT("Time left") } });
		Prize();
		Act(MakePair(MakeSheetButton(TEXT("Try a faster run"), true, [PC]() { PC->StartMission(); }),
			MakeSheetButton(TEXT("Close"), false, [this, PC]() { bFreeDrive = true; PC->StopMission(); })));
		break;
	}

	case ESheet::Lost:
		Say(TEXT("Time is up"), FString::Printf(TEXT("You passed %d of %d steps. Each run starts from the same place."), Run.GetStepIndex(), Run.GetStepCount()));
		Act(MakePair(MakeSheetButton(TEXT("Try again"), true, [PC]() { PC->StartMission(); }),
			MakeSheetButton(TEXT("Close"), false, [this, PC]() { bFreeDrive = true; PC->StopMission(); })));
		break;

	default:
		break;
	}
	AddToOverlay(SheetArea, MakeLiquidGlass(Body, CardRadius, FMargin(Dp(16.f)), ETldmGlassKind::Panel, true), HAlign_Fill, VAlign_Fill);
	ShowPanel(SheetArea, true, ESlateVisibility::SelfHitTestInvisible);
}

// ---------------------------------------------------------------------------
// Card: a part's text, or its question
// ---------------------------------------------------------------------------

void UTldmARScreen::ShowHotspot(int32 Index)
{
	const ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	if (!Exhibit || !Exhibit->Hotspots.IsValidIndex(Index) || !CardBody)
	{
		return;
	}
	CardHotspot = Index;
	QuizChoice = INDEX_NONE;
	bSkinsOpen = false;
	SetToolsOpen(false);
	RebuildCard();
	SetMorphOpen(CardMorph, true);
}

void UTldmARScreen::HideHotspot()
{
	if (Card)
	{
		SetMorphOpen(CardMorph, false);
	}
}

void UTldmARScreen::RebuildCard()
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC->GetSelectedExhibit();
	const FTldmHotspot& Spot = Exhibit->Hotspots[CardHotspot];
	CardBody->ClearChildren();
	CardMorph.bNewWords = true;
	UHorizontalBox* Head = MakeHBox();
	AddV(CardBody, Head);

	if (PC->GetMode() != ETldmARMode::Discover)
	{
		UVerticalBox* Titles = MakeVBox();
		AddV(Titles, MakeSheetTitle(Spot.Title));
		AddV(Titles, MakeText(FString::Printf(TEXT("Part %d of %d"), CardHotspot + 1, Exhibit->Hotspots.Num()), 14.f, TldmColors::GlassMute(), ETldmFont::Text, false));
		AddH(Head, Titles, FMargin(0.f), true);
		AddH(Head, MakeRound(TEXT("prev"), [this]() { StepHotspot(-1); }));
		AddH(Head, MakeRound(TEXT("next"), [this]() { StepHotspot(1); }));
		AddH(Head, MakeRound(TEXT("close"), [PC]() { PC->ClearHotspot(); }));
		AddV(CardBody, MakeText(Spot.Body, 15.f, TldmColors::White()), FMargin(0.f, Dp(8.f), 0.f, 0.f));
		return;
	}

	const FTldmQuiz& Quiz = Spot.Quiz;
	const bool bOpen = Quiz.IsValid() && QuizChoice == INDEX_NONE;
	if (bOpen)
	{
		AddH(Head, MakeText(Quiz.Question, 16.5f, TldmColors::White(), ETldmFont::TextBold), FMargin(0.f), true);
		AddH(Head, MakeRound(TEXT("close"), [PC]() { PC->ClearHotspot(); }), FMargin(Dp(6.f), 0.f, 0.f, 0.f)); // moves on to the next part
	}
	else if (Quiz.IsValid())
	{
		const FString Title = !bQuizCorrect ? FString(TEXT("Not this time")) : QuizAward > 0 ? FString::Printf(TEXT("Correct, +%d points"), QuizAward) : FString(TEXT("Correct"));
		AddH(Head, MakeSheetTitle(Title), FMargin(0.f), true);
		AddV(CardBody, MakeSheetText(bQuizCorrect ? FirstSentence(Spot.Body) : TEXT("You can try this one again next round.")), FMargin(0.f, Dp(4.f), 0.f, 0.f));
	}
	else
	{
		AddH(Head, MakeSheetTitle(TEXT("Found it")), FMargin(0.f), true);
	}

	const FMargin AnswerPadding(Dp(14.f), Dp(5.f));
	for (int32 i = 0; Quiz.IsValid() && i < Quiz.Choices.Num(); ++i)
	{
		const bool bRight = !bOpen && i == Quiz.Answer;
		const bool bWrong = !bOpen && i == QuizChoice && !bRight;
		if (!bOpen && !bRight && !bWrong)
		{
			continue;
		}
		const FLinearColor Ink = bRight ? TldmColors::RightInk() : TldmColors::White();
		UHorizontalBox* Line = MakeHBox();
		AddH(Line, MakeText(Quiz.Choices[i], 15.f, Ink, ETldmFont::TextBold), FMargin(0.f), true);
		if (UImage* Mark = bRight ? MakeIcon(TEXT("check"), Dp(22.f), Ink) : bWrong ? MakeIcon(TEXT("close"), Dp(20.f), Ink) : nullptr)
		{
			AddH(Line, Mark, FMargin(Dp(8.f), 0.f, 0.f, 0.f));
		}
		UWidget* Answer = nullptr;
		if (bOpen)
		{
			UButton* Button = MakeButton(Line, TldmColors::Clear(), Dp(13.f), AnswerPadding, [this, PC, i]()
			{
				QuizChoice = i;
				QuizAward = PC->AnswerQuiz(CardHotspot, i, bQuizCorrect).PointsAwarded;
				RebuildCard();
			});
			Answer = MakeLiquid(MakeLiquidGlass(Button, Dp(13.f), FMargin(0.f), ETldmGlassKind::Control, true), Button);
		}
		else
		{
			UOverlay* Middle = MakeOverlay();
			AddToOverlay(Middle, Line, HAlign_Fill, VAlign_Center);
			Answer = bRight ? MakeBox(TldmColors::RightFill(), Dp(13.f), AnswerPadding, Middle)
				: MakeOutlineBox(TldmColors::GlassButton(), TldmColors::WrongLine(), Dp(13.f), AnswerPadding, Middle, Dp(2.f));
		}
		USizeBox* Sized = MakeSizeBox(Answer);
		Sized->SetMinDesiredHeight(Dp(48.f));
		AddV(CardBody, Sized, FMargin(0.f, Dp(8.f), 0.f, 0.f));
	}
	if (!bOpen)
	{
		const bool bLast = PC->GetDiscoverStep() + 1 >= PC->GetDiscoverCount();
		AddV(CardBody, MakeSheetButton(bLast ? TEXT("See your result") : TEXT("Next part"), true, [PC]() { PC->NextDiscoverTarget(); }), FMargin(0.f, Dp(12.f), 0.f, 0.f));
	}
}

void UTldmARScreen::StepHotspot(int32 Direction)
{
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC ? PC->GetPlacedExhibit() : nullptr;
	const int32 Count = Exhibit ? Exhibit->GetHotspotCount() : 0;
	if (Count > 0)
	{
		PC->OpenHotspot((CardHotspot + Direction + Count) % Count); // counts as read
	}
}

FVector2D UTldmARScreen::FindCardPin()
{
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC ? PC->GetPlacedExhibit() : nullptr;
	FVector World;
	FVector2D Point;
	if (CardGlass && Exhibit && Exhibit->GetHotspotWorldLocation(CardHotspot, World)
		&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, World, Point, true))
	{
		CardPin = Point - FVector2D(GetCachedGeometry().GetLocalSize()) * 0.5;
	}
	return CardPin;
}

FVector2D UTldmARScreen::FindToolsHome()
{
	const FGeometry& Button = ToolsButton->GetCachedGeometry();
	const FVector2D Size(Button.GetLocalSize());
	if (ToolsButton->IsVisible() && Size.X > 1.0)
	{
		const FGeometry& Page = GetCachedGeometry();
		ToolsHome = FVector2D(Page.AbsoluteToLocal(Button.LocalToAbsolute(Size * 0.5))) - FVector2D(Page.GetLocalSize()) * 0.5;
	}
	return ToolsHome;
}

// ---------------------------------------------------------------------------
// Liquid panels
// ---------------------------------------------------------------------------

UWidget* UTldmARScreen::AddMorphGlass(UCanvasPanel* Root, float Radius, ETldmGlassKind Kind)
{
	UWidget* Glass = MakeLiquidGlass(nullptr, Radius, FMargin(0.f), Kind, true);
	if (FTldmGlassPiece* Piece = FindGlass(Glass))
	{
		Piece->bFreeShape = true;
	}
	Glass->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Root, Glass, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	return Glass;
}

void UTldmARScreen::SetUpMorph(FMorph& Morph, UWidget* Glass)
{
	Morph.Glass = Glass;
	Morph.ScaleX.Snap(1.f);
	Morph.ScaleY.Snap(1.f);
}

FVector2D UTldmARScreen::FindToolRest(int32 Index)
{
	// Worked out from the button, so it is known before the menu has been laid out.
	const float Gap = ToolsLift - BarBottom - LevelBarHeight * 0.5f;
	return FindToolsHome() - FVector2D(0.0, Gap + ToolCell * (ToolDrops.Num() - Index - 0.5f));
}

float UTldmARScreen::GetToolsTop()
{
	return static_cast<float>(GetCachedGeometry().GetLocalSize().Y * 0.5 + FindToolRest(0).Y) - ToolCell * 0.5f;
}

void UTldmARScreen::SetToolsShown(bool bShow)
{
	if (bShow == bToolsShown)
	{
		return;
	}
	bToolsShown = bShow;
	ToolsAge = 0.f;
	UWidget* Glass = ToolsGlass.Get();
	if (!Glass)
	{
		ShowPanel(ToolsColumn, bShow, ESlateVisibility::SelfHitTestInvisible);
		return;
	}
	if (bShow)
	{
		ToolsColumn->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Glass->SetVisibility(ESlateVisibility::HitTestInvisible);
		Glass->SetRenderOpacity(1.f);
	}
	else if (ToolsColumn->IsVisible())
	{
		ToolsColumn->SetVisibility(ESlateVisibility::HitTestInvisible); // TickTools hides it when all drops are back
	}
}

void UTldmARScreen::TickTools(float DeltaTime)
{
	UWidget* Glass = ToolsGlass.Get();
	FTldmGlassPiece* Piece = FindGlass(Glass);
	if (!Piece || !Glass->IsVisible())
	{
		return;
	}
	ToolsAge += DeltaTime;
	const FVector2D Home = FindToolsHome();
	const int32 Count = ToolDrops.Num();
	const bool bPicker = !bToolsShown && !ToolsButton->IsVisible(); // the skin picker takes this place: all leave at once
	const float Fade = bPicker ? FMath::Clamp(1.f - ToolsAge / 0.12f, 0.f, 1.f) : 1.f;
	float Loose = 0.f; // 0: all drops at rest, 1: at least one is on its way
	bool bAllHome = true;
	bool bTouched = false;
	FBox2D Around(ForceInit);
	Piece->Blobs.Reset();
	for (int32 i = 0; i < Count; ++i)
	{
		FToolDrop& Drop = ToolDrops[i];
		UWidget* Holder = Drop.Holder.Get();
		const FVector2D Rest = FindToolRest(i);
		// The one with the longest way leads and pulls the others along. On the way back the nearest goes first.
		if (bPicker || ToolsAge >= (bToolsShown ? i : Count - 1 - i) * 0.03f)
		{
			const FVector2D Goal = bToolsShown ? Rest : Home;
			Drop.X.Target = static_cast<float>(Goal.X);
			Drop.Y.Target = static_cast<float>(Goal.Y);
			Drop.Size.Target = bToolsShown ? 1.f : 0.8f;
		}
		const float Response = bToolsShown ? 0.36f : 0.28f;
		const float Damping = bToolsShown ? 0.68f : 0.95f;
		Drop.X.Step(Response, Damping, DeltaTime);
		Drop.Y.Step(Response, Damping, DeltaTime);
		Drop.Size.Step(Response, Damping, DeltaTime);

		const FVector2D At(Drop.X.Value, Drop.Y.Value);
		const float Away = static_cast<float>(FVector2D::Distance(At, Rest)) / ToolCell;
		if (Holder)
		{
			// Icon and label ride on their drop and show once it is clear of its neighbours.
			FWidgetTransform Transform;
			Transform.Translation = At - Rest;
			Transform.Scale = FVector2D(Drop.Size.Value, Drop.Size.Value);
			Holder->SetRenderTransform(Transform);
			Holder->SetRenderOpacity(Drop.bGone ? 0.f : FMath::Clamp((0.8f - Away) / 0.6f, 0.f, 1.f) * (bPicker ? FMath::Max(2.f * Fade - 1.f, 0.f) : 1.f));
		}
		if (Drop.bGone)
		{
			continue;
		}
		Loose = FMath::Max(Loose, FMath::Min(Away, 1.f));
		bAllHome &= FVector2D::Distance(At, Home) < 4.0;

		// A drop that shoots out gets longer along its way and thinner across it. A held one stretches with its button.
		const float Rush = FMath::Min(FMath::Abs(Drop.Y.Velocity) * 0.00006f, 0.22f);
		FVector2D Half(ToolHalf * Drop.Size.Value * (1.f - Rush * 0.5f), ToolHalf * Drop.Size.Value * (1.f + Rush));
		FVector2D Middle = At;
		if (const UButton* Button = Drop.Button.Get())
		{
			const FWidgetTransform Give = Button->GetRenderTransform();
			Half *= Give.Scale;
			Middle += Give.Translation * Drop.Size.Value;
		}
		Half = FVector2D(FMath::Max(Half.X, 1.0), FMath::Max(Half.Y, 1.0));
		if (Piece->Blobs.Num() < FTldmGlassPiece::MaxBlobs)
		{
			Piece->Blobs.Add(FVector4(Middle.X, Middle.Y, Half.X, Half.Y));
			Around += FBox2D(Middle - Half, Middle + Half);
		}
		bTouched |= bToolsShown && bFingerDown && FMath::Abs(FingerAt.X - Rest.X) < ToolHalf && FMath::Abs(FingerAt.Y - Rest.Y) < ToolHalf;
	}

	if (Piece->Blobs.Num() == 0 || (!bToolsShown && (bAllHome || ToolsAge > 0.9f)))
	{
		Glass->SetVisibility(ESlateVisibility::Collapsed);
		ToolsColumn->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	// On the way they hang together by necks, which thin out and break as the drops come to rest.
	Piece->BlobSoft = Dp(52.f) * Loose;
	Piece->Drop = FVector4(Home.X, Home.Y, bPicker ? 0.f : LevelBarHeight * 0.48f * Loose, Dp(38.f) * Loose);
	const FVector2D Middle = Around.GetCenter();
	const FVector2D Half = Around.GetExtent();
	Piece->Shape = FVector4(Middle.X, Middle.Y, Half.X, Half.Y);
	Piece->Glow.Target = bTouched ? 1.f : 0.f;
	if (bTouched)
	{
		Piece->Touch = FingerAt;
	}
	// The drops end behind the Tools button. While that is hidden (skin picker), they fade instead.
	Glass->SetRenderOpacity(Fade);
}

void UTldmARScreen::SetMorphOpen(FMorph& Morph, bool bOpen)
{
	UWidget* Glass = Morph.Glass.Get();
	UWidget* Panel = Morph.Panel.Get();
	if (!Panel)
	{
		return;
	}
	if (!Glass)
	{
		Morph.bOpen = bOpen;
		ShowPanel(Panel, bOpen, ESlateVisibility::Visible);
		return;
	}
	if (bOpen == Morph.bOpen)
	{
		return;
	}
	Morph.bOpen = bOpen;
	Morph.Age = 0.f;
	Morph.bHeld = false;
	Morph.bTookOver = false;
	if (!bOpen)
	{
		if (Panel->IsVisible())
		{
			Panel->SetVisibility(ESlateVisibility::HitTestInvisible); // TickMorph hides it when the drop is back home
		}
		return;
	}
	if (!Glass->IsVisible())
	{
		// Fresh start at home. If it was still closing, it carries on from where it is.
		Morph.Home = &Morph == &CardMorph ? FindCardPin() : FindToolsHome();
		Morph.X.Snap(static_cast<float>(Morph.Home.X));
		Morph.Y.Snap(static_cast<float>(Morph.Home.Y));
		Morph.HalfX.Snap(Morph.HomeHalf);
		Morph.HalfY.Snap(Morph.HomeHalf);
		Morph.ScaleX.Snap(1.f);
		Morph.ScaleY.Snap(1.f);
		Morph.PullX.Snap(0.f);
		Morph.PullY.Snap(0.f);
		Morph.RestHalf = FVector2D::ZeroVector;
		Panel->SetRenderOpacity(0.f);
	}
	Panel->SetVisibility(ESlateVisibility::Visible);
	Glass->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTldmARScreen::TickFinger()
{
	const bool bWasDown = bFingerDown;
	bFingerDown = false;
	const FSlateApplication& Slate = FSlateApplication::Get();
	FVector2D Screen = FVector2D::ZeroVector;
	if (const TSharedPtr<const FSlateUser> User = Slate.GetCursorUser())
	{
		for (int32 Finger = 0; Finger < 10 && !bFingerDown; ++Finger)
		{
			Screen = FVector2D(User->GetPointerPosition(Finger));
			bFingerDown = !Screen.IsZero(); // zero: this finger is not down
		}
	}
	if (!bFingerDown && Slate.GetPressedMouseButtons().Contains(EKeys::LeftMouseButton))
	{
		Screen = FVector2D(Slate.GetCursorPos());
		bFingerDown = true;
	}
	bFingerNew = bFingerDown && !bWasDown;
	if (bFingerDown)
	{
		const FGeometry& Page = GetCachedGeometry();
		FingerAt = FVector2D(Page.AbsoluteToLocal(Screen)) - FVector2D(Page.GetLocalSize()) * 0.5;
	}
}

float UTldmARScreen::GetMorphTop(const FMorph& Morph) const
{
	const FGeometry& Page = GetCachedGeometry();
	if (Morph.Glass.IsValid() && Morph.RestHalf.Y > 0.0)
	{
		return static_cast<float>(Page.GetLocalSize().Y * 0.5 + Morph.Rest.Y - Morph.RestHalf.Y); // not moved by a pull
	}
	const FGeometry& Panel = Morph.Panel->GetCachedGeometry();
	return static_cast<float>(FVector2D(Page.AbsoluteToLocal(Panel.LocalToAbsolute(FVector2D::ZeroVector))).Y);
}

void UTldmARScreen::TickMorph(FMorph& Morph, float DeltaTime)
{
	UWidget* Glass = Morph.Glass.Get();
	UWidget* Panel = Morph.Panel.Get();
	if (!Glass || !Panel || !Glass->IsVisible())
	{
		return;
	}
	const bool bCard = &Morph == &CardMorph;
	Morph.Age += DeltaTime;
	Morph.Home = bCard ? FindCardPin() : FindToolsHome();
	FVector4 Drop(0.0, 0.0, 0.0, 0.0);

	// ---- Where the glass is heading ----
	if (Morph.bOpen)
	{
		// Heads for the place of the words, whatever their length. The first frame has no layout yet.
		const FGeometry& Page = GetCachedGeometry();
		const FGeometry& Words = Panel->GetCachedGeometry();
		const FVector2D Size(Words.GetLocalSize());
		if (!Morph.bNewWords && Morph.Age > DeltaTime * 1.5f && Size.X > 1.0 && Size.Y > 1.0)
		{
			Morph.Rest = FVector2D(Page.AbsoluteToLocal(Words.LocalToAbsolute(Size * 0.5))) - FVector2D(Page.GetLocalSize()) * 0.5 - Morph.Shift;
			Morph.RestHalf = Size * 0.5;
			Morph.X.Target = static_cast<float>(Morph.Rest.X);
			Morph.Y.Target = static_cast<float>(Morph.Rest.Y);
			Morph.HalfX.Target = static_cast<float>(Morph.RestHalf.X);
			Morph.HalfY.Target = static_cast<float>(Morph.RestHalf.Y);
		}
		// A second drop stays near home, trails after the panel and is taken in.
		const float Left = FMath::Clamp(1.f - Morph.Age / Morph.DropSeconds, 0.f, 1.f);
		const FVector2D Trail = FMath::Lerp(Morph.Home, FVector2D(Morph.X.Value, Morph.Y.Value), 0.25 * (1.0 - Left));
		Drop = FVector4(Trail.X, Trail.Y, Morph.bTookOver ? 0.0 : Morph.HomeHalf * Morph.DropShare * Left, 120.0 * Left);
		// The words appear only once the glass is almost as large as they are, so none show outside it.
		const float Filled = Morph.RestHalf.X > 0.0
			? static_cast<float>(FMath::Min(Morph.HalfX.Value / Morph.RestHalf.X, Morph.HalfY.Value / Morph.RestHalf.Y)) : 0.f;
		const float WordAlpha = Morph.Age > 0.10f ? FMath::Clamp((Filled - 0.90f) / 0.10f, 0.f, 1.f) : 0.f;
		Panel->SetRenderOpacity(Morph.bNewWords ? 0.f : FMath::Max(Panel->GetRenderOpacity(), WordAlpha));
		Morph.bNewWords = false;
	}
	else
	{
		Morph.X.Target = static_cast<float>(Morph.Home.X);
		Morph.Y.Target = static_cast<float>(Morph.Home.Y);
		Morph.HalfX.Target = Morph.HomeHalf;
		Morph.HalfY.Target = Morph.HomeHalf;
		Panel->SetRenderOpacity(FMath::Min(Panel->GetRenderOpacity(), 1.f - FMath::Clamp(Morph.Age / 0.10f, 0.f, 1.f)));
		if (!bCard)
		{
			// The button reaches out for the menu again.
			Drop = FVector4(Morph.Home.X, Morph.Home.Y, Morph.HomeHalf * Morph.DropShare, 90.0 * FMath::Clamp(Morph.Age / 0.12f, 0.f, 1.f));
		}
	}
	const float Response = Morph.bOpen ? 0.35f : 0.30f;
	const float Damping = Morph.bOpen ? (bCard ? 0.75f : 0.66f) : 0.95f; // the small menu may swing a little more than a card full of text
	Morph.X.Step(Response, Damping, DeltaTime);
	Morph.Y.Step(Response, Damping, DeltaTime);
	Morph.HalfX.Step(Response, Damping, DeltaTime);
	Morph.HalfY.Step(Response, Damping, DeltaTime);

	// ---- The finger on it: the same stretch as a button ----
	FVector2D Scale(1.f, 1.f);
	FVector2D Offset = FVector2D::ZeroVector;
	if (Morph.bOpen && bFingerNew && Morph.RestHalf.X > 0.0
		&& FMath::Abs(FingerAt.X - Morph.Rest.X) < Morph.RestHalf.X && FMath::Abs(FingerAt.Y - Morph.Rest.Y) < Morph.RestHalf.Y)
	{
		Morph.bHeld = true;
		Morph.Press = FingerAt;
	}
	else if (Morph.bHeld && !bFingerDown)
	{
		Morph.bHeld = false;
	}
	if (Morph.bHeld)
	{
		TldmGlass::Stretch(FingerAt - Morph.Press, Morph.RestHalf * 2.0, Scale, Offset);
	}
	Morph.ScaleX.Target = static_cast<float>(Scale.X);
	Morph.ScaleY.Target = static_cast<float>(Scale.Y);
	Morph.PullX.Target = static_cast<float>(Offset.X);
	Morph.PullY.Target = static_cast<float>(Offset.Y);
	for (FTldmGlassSpring* Spring : { &Morph.ScaleX, &Morph.ScaleY, &Morph.PullX, &Morph.PullY })
	{
		Spring->Step(0.306f, 0.39f, DeltaTime); // the feel of all elastic buttons
	}

	// ---- Draw ----
	float HalfX = FMath::Max(Morph.HalfX.Value, 4.f);
	float HalfY = FMath::Max(Morph.HalfY.Value, 4.f);
	const float Largest = FMath::Max(HalfX, HalfY);
	if (!Morph.bOpen && (Morph.Age > 0.6f || Largest < Morph.HomeHalf + 6.f))
	{
		Glass->SetVisibility(ESlateVisibility::Collapsed);
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		Panel->SetRenderTransform(FWidgetTransform());
		Morph.Shift = FVector2D::ZeroVector;
		return;
	}
	if (!bCard)
	{
		// A drop that shoots out gets thinner across its way.
		HalfX *= 1.f - FMath::Min(FMath::Abs(Morph.HalfY.Velocity) / FMath::Max(HalfY, 1.f) * 0.014f, 0.10f);
	}
	const FVector2D Middle(Morph.X.Value + Morph.PullX.Value, Morph.Y.Value + Morph.PullY.Value);
	if (Morph.RestHalf.X > 0.0)
	{
		// The content rides on the glass: it moves, swells and gives way with it.
		const FVector2D Fill(FMath::Clamp(HalfX / Morph.RestHalf.X, 0.9, 1.1), FMath::Clamp(HalfY / Morph.RestHalf.Y, 0.9, 1.1));
		FWidgetTransform Transform;
		Transform.Scale = FVector2D(Morph.ScaleX.Value, Morph.ScaleY.Value) * Fill;
		Transform.Translation = Middle - Morph.Rest;
		Morph.Shift = Transform.Translation;
		Panel->SetRenderTransform(Transform);
	}
	Glass->SetRenderOpacity(Morph.bOpen ? (Morph.bTookOver ? 1.f : FMath::Clamp(Morph.Age / 0.06f, 0.f, 1.f))
		: FMath::Clamp((Largest - Morph.HomeHalf) / 40.f, 0.f, 1.f));
	if (FTldmGlassPiece* Piece = FindGlass(Glass))
	{
		Piece->Shape = FVector4(Middle.X, Middle.Y, HalfX * Morph.ScaleX.Value, HalfY * Morph.ScaleY.Value);
		Piece->Drop = Drop;
		Piece->Glow.Target = Morph.bHeld ? 1.f : 0.f;
		if (Morph.bHeld)
		{
			Piece->Touch = FingerAt;
		}
	}
}

// ---------------------------------------------------------------------------
// Pins
// ---------------------------------------------------------------------------

int32 UTldmARScreen::FindPinAt(const FVector2D& ViewportPixels) const
{
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	return PinLayer ? PinLayer->FindPinAt(ViewportPixels / Scale) : INDEX_NONE;
}

void UTldmARScreen::ShowMiss(const FVector2D& ViewportPixels)
{
	if (PinLayer)
	{
		PinLayer->ShowMiss(ViewportPixels / FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f));
	}
}

void UTldmARScreen::TickPins(ESheet Sheet)
{
	PinLayer->bWanted = !bToolsOpen && (Sheet == ESheet::None || Sheet == ESheet::ExploreDone);
	const FGeometry& Page = GetCachedGeometry();
	const float Height = static_cast<float>(Page.GetLocalSize().Y);
	// Top or bottom edge of a widget on this page.
	auto EdgeOf = [&Page](const UWidget* Widget, float Share)
	{
		const FGeometry& Geometry = Widget->GetCachedGeometry();
		return static_cast<float>(FVector2D(Page.AbsoluteToLocal(Geometry.LocalToAbsolute(FVector2D(Geometry.GetLocalSize()) * Share))).Y);
	};
	float Lowest = Height - ScreenEdge;
	if (CardMorph.bOpen && Card->IsVisible()) { Lowest = GetMorphTop(CardMorph); }
	else if (SkinsMorph.bOpen && SkinsPanel->IsVisible()) { Lowest = GetMorphTop(SkinsMorph); }
	else if (SheetArea->IsVisible()) { Lowest = EdgeOf(SheetArea, 0.f); }
	else if (ModeStack->IsVisible()) { Lowest = EdgeOf(ModeStack, 0.f); }
	if (bToolsShown && ToolDrops.Num() > 0) { Lowest = FMath::Min(Lowest, GetToolsTop()); }
	float Highest = EdgeOf(TopArea, 1.f);
	if (Prompt->IsVisible()) { Highest = EdgeOf(TipStack, 0.f) + static_cast<float>(Prompt->GetCachedGeometry().GetLocalSize().Y); } // where it settles
	PinLayer->Covered = FMargin(ScreenEdge, Highest, ScreenEdge, FMath::Max(Height - Lowest, 0.f));

	if (Height > 0.f)
	{
		if (CommandRow->IsVisible()) { Lowest = FMath::Min(Lowest, EdgeOf(CommandRow, 0.f)); }
		const float TipLow = LastTip.IsEmpty() ? 0.f : EdgeOf(TipStack, 0.f) + static_cast<float>(TipBox->GetCachedGeometry().GetLocalSize().Y); // where it settles
		GetAppController()->SetCoveredView(PinLayer->Covered.Top / Height, FMath::Clamp((Height - Lowest) / Height, 0.f, 0.6f), TipLow / Height);
	}
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void UTldmARScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	ATldmPlayerController* PC = GetAppController();
	if (PC && TopArea)
	{
		const ATldmARManager* AR = PC->GetARManager();
		SinceSurface = AR && AR->HasCenterHit() ? 0.f : SinceSurface + InDeltaTime;

		const ESheet Sheet = GetSheet();
		RefreshFoot(Sheet);
		RefreshTop(Sheet);
		RefreshPrompt(Sheet, InDeltaTime);
		RefreshTip();
		RefreshSkins(Sheet);
		RefreshSheet(Sheet);
		UpdateActions();
		UpdateSimulation(InDeltaTime);
		UpdateHud();
		TickBarrierGlow(InDeltaTime);
		TickPins(Sheet);
		// Before the parent's tick, which sends the glass values to the material.
		TickModeSwitch(InDeltaTime);
		TickThrottle(InDeltaTime);
		TickFinger();
		TickMorph(CardMorph, InDeltaTime);
		TickTools(InDeltaTime);
		TickMorph(SkinsMorph, InDeltaTime);
	}
	Super::NativeTick(MyGeometry, InDeltaTime);
}

void UTldmARScreen::UpdateActions()
{
	const ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();
	if (!Exhibit)
	{
		return;
	}
	for (const FActionButton& Entry : ActionButtons)
	{
		UButton* Button = Entry.Button.Get();
		UTextBlock* Label = Entry.Label.Get();
		if (!Button || !Label)
		{
			continue;
		}
		const bool bOn = Exhibit->IsActionActive(Entry.Action);
		const FLinearColor Color = bOn ? TldmColors::Navy() : TldmColors::White();
		SetLit(Entry.Glass.Get(), Button, bOn);
		Label->SetText(FText::FromString(Exhibit->GetActionLabel(Entry.Action, bOn)));
		Label->SetColorAndOpacity(FSlateColor(Color));
		if (UImage* Icon = Entry.Icon.Get())
		{
			Icon->SetColorAndOpacity(Color);
		}
	}
}

void UTldmARScreen::SetThrottle(float Value)
{
	ThrottleValue = FMath::Clamp(Value, 0.f, 1.f);
	const int32 Percent = FMath::RoundToInt(ThrottleValue * 100.f);
	ThrottleKnob->SetRenderTranslation(FVector2D(0.f, -ThrottleTravel * ThrottleValue));
	ThrottleWords->SetRenderTranslation(FVector2D(0.f, -ThrottleTravel * ThrottleValue));
	ThrottleText->SetText(FText::FromString(Percent > 0 ? FString::Printf(TEXT("%d%%"), Percent) : FString(TEXT("Stop"))));
}

void UTldmARScreen::TickThrottle(float DeltaTime)
{
	UWidget* Glass = ThrottleTop.Glass.Get();
	if (!Glass)
	{
		return; // no bent glass on this device: the knob stays solid
	}
	ThrottleLift.Step(0.30f, 0.62f, DeltaTime);
	const float Up = ThrottleLift.Value;
	const float Clear = FMath::Clamp(Up * 1.6f, 0.f, 1.f);
	const float Width = static_cast<float>(ThrottleKnob->GetCachedGeometry().GetLocalSize().X);
	const float FromBottom = KnobGap + KnobHeight * 0.5f + ThrottleTravel * ThrottleValue;
	ThrottleLens.bDark = true;
	ThrottleLens.Lens = FVector4(0.0, ThrottleHeight * 0.5f - FromBottom, Width * 0.5f + Dp(7.f) * Up, KnobHeight * 0.5f + Dp(4.f) * Up);
	ThrottleLens.LensCorner = Dp(14.f);
	ThrottleLens.LensLift = Clear;
	UpdateLensTop(ThrottleTop, ThrottleLens, TldmColors::Brass().CopyWithNewOpacity(0.5f));
	const float Shown = ThrottleLens.LensPart == ETldmLensPart::Bar ? Clear : 0.f; // the lens is ready
	ThrottleKnob->SetRenderOpacity(1.f - Shown);
	for (int32 i = 0; i < ThrottleMarks.Num(); ++i)
	{
		// A mark bends at the rim of the lens, but it must not cross out the number.
		const float Away = FMath::Abs(ThrottleValue - i * 0.25f) * ThrottleTravel;
		ThrottleMarks[i]->SetRenderOpacity(FMath::Lerp(1.f, FMath::SmoothStep(Dp(5.f), Dp(13.f), Away), Shown));
	}
	ThrottleText->SetColorAndOpacity(FSlateColor(FMath::Lerp(TldmColors::OnBrass(), TldmColors::White(), Shown)));
}

void UTldmARScreen::UpdateSimulation(float DeltaTime)
{
	ATldmPlayerController* PC = GetAppController();
	if (PC->GetMode() != ETldmARMode::Operate)
	{
		return;
	}
	if (!bHelmHeld)
	{
		HelmAngle = FMath::FInterpTo(HelmAngle, 0.f, DeltaTime, 4.f);
	}
	const int32 Degrees = FMath::RoundToInt(FMath::Abs(HelmAngle));
	const float Direction = HelmAngle < 0.f ? -1.f : 1.f;
	HelmGrip->SetRenderTransformAngle(HelmAngle);
	for (int32 i = 0; i < HelmArc.Num(); ++i)
	{
		const bool bFilled = FMath::Abs(HelmAngle) > HelmStep * (i + 0.5f);
		HelmArc[i]->SetVisibility(bFilled ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		HelmArc[i]->SetRenderTransformAngle(Direction * HelmStep * (i + 0.5f));
	}
	HelmAngleText->SetText(FText::FromString(FString::Printf(TEXT("%d\u00B0"), Degrees)));
	HelmSideText->SetText(FText::FromString(Degrees == 0 ? TEXT("Midships") : HelmAngle > 0.f ? TEXT("Starboard") : TEXT("Port")));
	PC->SetSimInput(ThrottleValue, HelmAngle / MaxHelmAngle);
}

void UTldmARScreen::AddBarrierGlow(UCanvasPanel* Root)
{
	constexpr int32 Steps = 64;
	constexpr float Depth = Dp(40.f);
	const FColor Red = TldmColors::Barrier().ToFColor(true);
	const FAnchors Sides[] = { FAnchors(0.f, 0.f, 0.f, 1.f), FAnchors(1.f, 0.f, 1.f, 1.f), FAnchors(0.f, 0.f, 1.f, 0.f), FAnchors(0.f, 1.f, 1.f, 1.f) };
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const bool bUpright = Side < 2;
		const bool bFromEnd = Side == 1 || Side == 3;
		// Strongest at the edge of the screen, and fading softly inwards. A picture, because strips of colour show as bands.
		TArray64<uint8> Pixels;
		for (int32 i = 0; i < Steps; ++i)
		{
			const float Share = 1.f - static_cast<float>(bFromEnd ? Steps - 1 - i : i) / (Steps - 1);
			Pixels.Append({ Red.B, Red.G, Red.R, static_cast<uint8>(FMath::RoundToInt(255.f * 0.75f * Share * Share)) });
		}
		UTexture2D* Fade = UTexture2D::CreateTransient(bUpright ? Steps : 1, bUpright ? 1 : Steps, PF_B8G8R8A8, NAME_None, Pixels);
		Fade->SRGB = true;
		Fade->AddressX = TA_Clamp;
		Fade->AddressY = TA_Clamp;
		Fade->Filter = TF_Bilinear;
		Fade->UpdateResource();
		UImage* Glow = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Glow->SetBrushFromTexture(Fade);
		Glow->SetVisibility(ESlateVisibility::Collapsed);
		AddToCanvas(Root, Glow, Sides[Side], bUpright ? FMargin(0.f, 0.f, Depth, 0.f) : FMargin(0.f, 0.f, 0.f, Depth),
			FVector2D(Side == 1 ? 1.f : 0.f, Side == 3 ? 1.f : 0.f));
		BarrierGlows.Add(Glow);
	}
}

void UTldmARScreen::TickBarrierGlow(float DeltaTime)
{
	constexpr float GlowSeconds = 1.3f;
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();
	const int32 Hits = Exhibit ? Exhibit->GetBarrierHits() : 0;
	const bool bNew = Hits > BarrierHits;
	BarrierHits = Hits;
	if (bNew)
	{
		BarrierAge = 0.f;
		for (int32 i = 0; i < BarrierGlows.Num(); ++i)
		{
			BarrierGlows[i]->SetVisibility(i == Exhibit->GetBarrierSide() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
		const double Now = FPlatformTime::Seconds();
		if (Now - BarrierTold > 10.0)
		{
			BarrierTold = Now;
			PC->ShowToast(TEXT("Edge of the area. Turning back."));
		}
	}
	if (BarrierAge > GlowSeconds)
	{
		return;
	}
	BarrierAge += DeltaTime;
	const float Light = FMath::SmoothStep(0.f, 0.1f, BarrierAge) * (1.f - FMath::SmoothStep(0.35f, GlowSeconds, BarrierAge));
	for (UWidget* Glow : BarrierGlows)
	{
		Glow->SetRenderOpacity(Light);
		if (BarrierAge > GlowSeconds)
		{
			Glow->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UTldmARScreen::UpdateHud()
{
	const ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();
	if (HudStats && Exhibit)
	{
		HudStats->SetText(FText::FromString(FString::Printf(TEXT("%d kn, heading %03d"), FMath::RoundToInt(Exhibit->GetSpeedKnots()),
			FMath::RoundToInt(Exhibit->GetHeadingDegrees()) % 360)));
	}
	const FTldmMissionRun& Run = PC->GetMissionRun();
	if (!Run.IsRunning() || !HudStep || !HudTime)
	{
		return;
	}
	const float Left = Run.GetTimeLeft();
	HudTime->SetText(FText::FromString(FormatClock(Left)));
	// The last ten seconds turn gold, so the visitor feels the pressure without reading numbers.
	HudTime->SetColorAndOpacity(FSlateColor(Left <= 10.f ? TldmColors::Brass() : TldmColors::White()));
	FString Step = Run.GetStepLabel();
	if (Run.GetHoldProgress() > 0.f)
	{
		Step += FString::Printf(TEXT(", %d%%"), FMath::RoundToInt(Run.GetHoldProgress() * 100.f));
	}
	HudStep->SetText(FText::FromString(Step));
}
