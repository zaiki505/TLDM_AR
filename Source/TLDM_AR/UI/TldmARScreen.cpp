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

namespace
{
	constexpr float ScreenEdge = Dp(12.f);            // gap between the controls and the edge of the screen
	constexpr float LevelBarHeight = Dp(58.f);       // level switch and Tools button
	constexpr float BarBottom = Dp(14.f);
	constexpr float AboveBar = Dp(84.f);        // bottom edge of a panel that stands above the level switch
	constexpr float BarInset = Dp(5.f);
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

	if (TldmGlass::CanBend())
	{
		CardGlass = MakeLiquidGlass(nullptr, CardRadius, FMargin(0.f), ETldmGlassKind::Panel, true);
		if (FTldmGlassPiece* Piece = FindGlass(CardGlass))
		{
			Piece->bFreeShape = true;
		}
		CardGlass->SetVisibility(ESlateVisibility::Collapsed);
		AddToCanvas(Root, CardGlass, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	}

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
	Card->SetVisibility(ESlateVisibility::Collapsed); // shown by SetCardOpen
	CardSlot = AddToCanvas(Canvas, Card, Bottom, FMargin(ScreenEdge, -AboveBar, ScreenEdge, 0.f), FVector2D(0.f, 1.f), true);

	SheetArea = AddArea(Bottom, FMargin(ScreenEdge, -ScreenEdge, ScreenEdge, 0.f), FVector2D(0.f, 1.f));
	SheetArea->SetVisibility(ESlateVisibility::Collapsed);
	SheetSlot = Cast<UCanvasPanelSlot>(SheetArea->Slot);

	BuildModeSwitch(Canvas);
	ToolsColumn = AddArea(Corner, FMargin(-ScreenEdge, -Dp(80.f), 0.f, 0.f), FVector2D(1.f, 1.f));
	ToolsColumn->SetVisibility(ESlateVisibility::Collapsed);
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
	TipSlot = AddToCanvas(Canvas, TipBox, FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(ScreenEdge, Dp(56.f), ScreenEdge, 0.f), FVector2D::ZeroVector, true);

	LastMode = PC ? PC->GetMode() : ETldmARMode::Explore;
	OnModeChanged();
}

UWidget* UTldmARScreen::MakeRound(const FString& Icon, ETldmGlassKind Kind, TFunction<void()> OnClick)
{
	UButton* Button = MakeButton(MakeLabel(Icon, FString(), 0.f, TldmColors::White(), Dp(22.f)), TldmColors::Clear(), 999.f, FMargin(0.f), MoveTemp(OnClick));
	return MakeSizeBox(MakeLiquid(MakeLiquidGlass(Button, 999.f, FMargin(0.f), Kind, true), Button, FMargin(Dp(3.f))), Dp(48.f), Dp(48.f));
}

UWidget* UTldmARScreen::MakeSheetButton(const FString& Label, bool bMain, TFunction<void()> OnClick)
{
	UButton* Button = MakeButton(MakeLabel(FString(), Label, 15.5f, bMain ? TldmColors::OnBrass() : TldmColors::White()), TldmColors::Clear(), Dp(14.f),
		FMargin(Dp(6.f), 0.f), MoveTemp(OnClick));
	UWidget* Glass = MakeLiquidGlass(Button, Dp(14.f), FMargin(0.f), ETldmGlassKind::Inset, true, bMain ? TldmColors::Brass() : TldmColors::Clear());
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

UWidget* UTldmARScreen::MakeTool(const FString& Icon, const FString& Label, const FVector2D& Size, float Radius, bool bOn, bool bOwnGlass,
	TFunction<void()> OnClick, FActionButton* Out)
{
	const FLinearColor Color = bOn ? TldmColors::Navy() : TldmColors::White();
	UImage* IconImage = nullptr;
	UTextBlock* Text = nullptr;
	// White, and tinted by state, so it can change without being rebuilt.
	UButton* Button = MakeButton(MakeStackedLabel(Icon, Label, 12.f, Dp(bOwnGlass ? 20.f : 22.f), Color, &IconImage, &Text),
		TldmColors::White(), Radius, FMargin(0.f), MoveTemp(OnClick));
	Button->SetBackgroundColor(bOn ? TldmColors::White(0.92f) : TldmColors::Clear());
	if (Out)
	{
		Out->Button = Button;
		Out->Icon = IconImage;
		Out->Label = Text;
	}
	UWidget* Visual = bOwnGlass ? MakeLiquidGlass(Button, Radius, FMargin(0.f), ETldmGlassKind::Control, true) : Button;
	return MakeSizeBox(MakeLiquid(Visual, Button), static_cast<float>(Size.X), static_cast<float>(Size.Y));
}

UWidget* UTldmARScreen::MakeAction(ETldmAction Action, const FVector2D& Size, float Radius, bool bOwnGlass)
{
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();
	const bool bOn = Exhibit->IsActionActive(Action);
	FActionButton Entry;
	Entry.Action = Action;
	UWidget* Tool = MakeTool(ActionIconName(Action, Exhibit->IsPlane(), bOn), Exhibit->GetActionLabel(Action, bOn), Size, Radius, bOn, bOwnGlass,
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
		AddToOverlay(Lever, MakeSizeBox(Mark, 0.f, Dp(16.f)), HAlign_Fill, VAlign_Bottom,
			FMargin(Dp(9.f), 0.f, Dp(9.f), KnobGap + KnobHeight * 0.5f - Dp(8.f) + ThrottleTravel * i * 0.25f));
	}
	ThrottleText = MakeText(TEXT("Stop"), 17.f, TldmColors::OnBrass(), ETldmFont::Title, false, ETextJustify::Center);
	UOverlay* KnobText = MakeOverlay();
	AddToOverlay(KnobText, ThrottleText, HAlign_Center, VAlign_Center);
	ThrottleKnob = MakeSizeBox(MakeBox(TldmColors::Brass(), Dp(14.f), FMargin(0.f), KnobText), 0.f, KnobHeight);
	AddToOverlay(Lever, ThrottleKnob, HAlign_Fill, VAlign_Bottom, FMargin(KnobGap));

	TWeakObjectPtr<UWidget> WeakLever(Lever);
	UTldmTouchPad* ThrottlePad = MakeTouchPad();
	ThrottlePad->OnPad = [this, PC, WeakLever](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		// The lever swells slightly while held and bounces when let go.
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
			AddH(Row, MakeAction(Actions[i], FVector2D(Dp(56.f), Dp(48.f)), Dp(15.f), true), FMargin(i % 2 ? Dp(8.f) : 0.f, 0.f, 0.f, 0.f));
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
	UWidget* Disc = MakeLiquidGlass(Button, 999.f, FMargin(0.f), ETldmGlassKind::Control, true, bToolsOpen ? TldmColors::White() : TldmColors::Clear());
	AddToOverlay(ToolsButton, MakeSizeBox(MakeLiquid(Disc, Button), LevelBarHeight, LevelBarHeight), HAlign_Fill, VAlign_Fill);

	if (!bToolsOpen)
	{
		return; // the column keeps its buttons while it is hidden
	}
	ToolsColumn->ClearChildren();
	const FVector2D Cell(Dp(48.f), Dp(52.f));
	UVerticalBox* Column = MakeVBox();
	AddV(Column, MakeTool(PC->IsCameraOn() ? TEXT("camera") : TEXT("camera_off"), TEXT("Camera"), Cell, Dp(24.f), PC->IsCameraOn(), false,
		[this, PC]() { SetToolsOpen(false); PC->ToggleCamera(); }));
	AddV(Column, MakeTool(TEXT("palette"), TEXT("Skin"), Cell, Dp(24.f), false, false,
		[this, PC]() { SetToolsOpen(false); PC->ClearHotspot(); bSkinsOpen = true; }));
	AddV(Column, MakeTool(TEXT("reset"), TEXT("Reset"), Cell, Dp(24.f), false, false,
		[this, PC]() { SetToolsOpen(false); PC->ResetView(); }));
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();
	if (Exhibit && PC->IsInspectMode()) // in Command they stand beside the helm
	{
		ActionButtons.Reset();
		for (const ETldmAction Action : Exhibit->GetAvailableActions())
		{
			if (Action != ETldmAction::Patrol) // driving, so only in Command
			{
				AddV(Column, MakeAction(Action, Cell, Dp(24.f), false));
			}
		}
	}
	AddToOverlay(ToolsColumn, MakeLiquidGlass(Column, LevelBarHeight * 0.5f, FMargin(BarInset), ETldmGlassKind::Panel, true), HAlign_Fill, VAlign_Fill);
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
				Task = bFinding ? FString::Printf(TEXT("Tap the %s"), *Exhibit->Hotspots[Target].Title) : Exhibit->Hotspots[Target].Title;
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

	auto MakeTextButton = [this](const FString& Label, float Width, float Height, ETldmGlassKind Kind, const FLinearColor& Tint, const FLinearColor& Ink, TFunction<void()> OnClick)
	{
		const float Radius = Kind == ETldmGlassKind::Inset ? Dp(14.f) : 999.f;
		UButton* Button = MakeButton(MakeLabel(FString(), Label, 15.f, Ink), TldmColors::Clear(), Radius, FMargin(0.f), MoveTemp(OnClick));
		return MakeSizeBox(MakeLiquid(MakeLiquidGlass(Button, Radius, FMargin(0.f), Kind, true, Tint), Button, FMargin(0.f, Dp((48.f - Height) * 0.5f))), Dp(Width), Dp(48.f));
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
		AddH(Line, MakeTextButton(TEXT("Stop"), 58.f, 38.f, ETldmGlassKind::Inset, TldmColors::Clear(), TldmColors::White(), [PC]() { PC->StopMission(); }));
		UVerticalBox* Body = MakeVBox();
		AddV(Body, Line);
		AddV(Body, MakeTicks(Run.GetStepIndex(), Run.GetStepCount(), TldmColors::Brass(), TldmColors::White(0.28f)), FMargin(0.f, Dp(1.f), Dp(10.f), 0.f));
		AddToOverlay(TopArea, MakeLiquidGlass(Body, Dp(20.f), FMargin(Dp(16.f), Dp(2.f), Dp(6.f), Dp(8.f)), ETldmGlassKind::Panel, true), HAlign_Fill, VAlign_Top);
		return;
	}

	UHorizontalBox* Bar = MakeHBox();
	AddH(Bar, MakeRound(TEXT("back"), ETldmGlassKind::Control, [PC]() { PC->GoBack(); }), FMargin(-Dp(3.f), 0.f, Dp(4.f), 0.f));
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
			AddH(Bar, MakeTextButton(TEXT("Start mission"), 122.f, 42.f, ETldmGlassKind::Control, TldmColors::Brass(), TldmColors::OnBrass(), [PC]() { PC->StartMission(); }),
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

void UTldmARScreen::RefreshTip()
{
	ATldmPlayerController* PC = GetAppController();
	FString Tip;
	if (!PC->GetActiveToast(Tip) && PC->GetMode() == ETldmARMode::Discover && PC->GetDiscoverStage() == ETldmDiscoverStage::Finding)
	{
		Tip = PC->GetDiscoverTip();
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
	ShowPanel(ToolsColumn, bFoot && bToolsOpen, ESlateVisibility::SelfHitTestInvisible);
	ShowPanel(SkipButton, bFoot && !bToolsOpen && PC->GetMode() == ETldmARMode::Discover && PC->GetDiscoverStage() == ETldmDiscoverStage::Finding,
		ESlateVisibility::SelfHitTestInvisible);

	const bool bCommand = PC->GetMode() == ETldmARMode::Operate && PC->HasPlacedExhibit() && Sheet == ESheet::None && !bToolsOpen;
	CommandSlot->SetOffsets(FMargin(ScreenEdge, -(bRunning ? Dp(16.f) : AboveBar), ScreenEdge, 0.f));
	ShowPanel(CommandRow, bCommand, ESlateVisibility::SelfHitTestInvisible);
	if (!bCommand)
	{
		bHelmHeld = false;
	}

	CardSlot->SetOffsets(FMargin(ScreenEdge, -(PC->GetMode() == ETldmARMode::Discover ? ScreenEdge : AboveBar), ScreenEdge, 0.f));
	SheetSlot->SetOffsets(FMargin(ScreenEdge, -(bFoot ? AboveBar : ScreenEdge), ScreenEdge, 0.f));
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
	AddH(Head, MakeRound(TEXT("close"), ETldmGlassKind::Inset, [this]() { bSkinsOpen = false; }));

	UHorizontalBox* Row = MakeHBox();
	for (const FTldmSkin& Skin : Progress->GetSkins())
	{
		const bool bChosen = Selected && Selected->Id == Skin.Id;
		const bool bUnlocked = Progress->IsSkinUnlocked(Exhibit->Id, Skin);
		UOverlay* Frame = MakeOverlay();
		AddToOverlay(Frame, MakeOutlineBox(bChosen ? TldmColors::Hex(0xDDE4E9) : TldmColors::GlassButton(), bChosen ? TldmColors::Brass() : TldmColors::Clear(), Dp(12.f),
			FMargin(0.f), nullptr, Dp(3.f)), HAlign_Fill, VAlign_Fill);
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

void UTldmARScreen::RefreshSheet(ESheet Sheet)
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	if (!Exhibit || !Progress)
	{
		return;
	}
	const ATldmARManager* AR = PC->GetARManager();
	const bool bLost = AR && AR->GetTracking() == ETldmTracking::Limited;
	const FTldmSkin* Skin = PC->GetSelectedSkin();
	const FString Key = FString::Printf(TEXT("%d|%d|%s"), static_cast<int32>(Sheet), Sheet == ESheet::Scan && bLost ? 1 : 0,
		Sheet == ESheet::Skins && Skin ? *Skin->Id : TEXT(""));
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

	case ESheet::Skins:
		AddV(Body, MakeSkinPicker());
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
	SetCardOpen(true);
}

void UTldmARScreen::HideHotspot()
{
	if (Card)
	{
		SetCardOpen(false);
	}
}

void UTldmARScreen::RebuildCard()
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC->GetSelectedExhibit();
	const FTldmHotspot& Spot = Exhibit->Hotspots[CardHotspot];
	CardBody->ClearChildren();
	UHorizontalBox* Head = MakeHBox();
	AddV(CardBody, Head);

	if (PC->GetMode() != ETldmARMode::Discover)
	{
		UVerticalBox* Titles = MakeVBox();
		AddV(Titles, MakeSheetTitle(Spot.Title));
		AddV(Titles, MakeText(FString::Printf(TEXT("Part %d of %d"), CardHotspot + 1, Exhibit->Hotspots.Num()), 14.f, TldmColors::GlassMute(), ETldmFont::Text, false));
		AddH(Head, Titles, FMargin(0.f), true);
		AddH(Head, MakeRound(TEXT("prev"), ETldmGlassKind::Inset, [this]() { StepHotspot(-1); }));
		AddH(Head, MakeRound(TEXT("next"), ETldmGlassKind::Inset, [this]() { StepHotspot(1); }));
		AddH(Head, MakeRound(TEXT("close"), ETldmGlassKind::Inset, [PC]() { PC->ClearHotspot(); }));
		AddV(CardBody, MakeText(Spot.Body, 15.f, TldmColors::White()), FMargin(0.f, Dp(8.f), 0.f, 0.f));
		return;
	}

	const FTldmQuiz& Quiz = Spot.Quiz;
	const bool bOpen = Quiz.IsValid() && QuizChoice == INDEX_NONE;
	if (bOpen)
	{
		AddH(Head, MakeText(Quiz.Question, 16.5f, TldmColors::White(), ETldmFont::TextBold), FMargin(0.f), true);
		AddH(Head, MakeRound(TEXT("close"), ETldmGlassKind::Inset, [PC]() { PC->ClearHotspot(); }), FMargin(Dp(6.f), 0.f, 0.f, 0.f)); // moves on to the next part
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
			Answer = MakeLiquid(MakeLiquidGlass(Button, Dp(13.f), FMargin(0.f), ETldmGlassKind::Inset, true), Button);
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

void UTldmARScreen::SetCardOpen(bool bOpen)
{
	if (!CardGlass)
	{
		ShowPanel(Card, bOpen, ESlateVisibility::Visible);
		return;
	}
	if (bOpen == bCardOpen)
	{
		return;
	}
	bCardOpen = bOpen;
	CardAge = 0.f;
	if (!bOpen)
	{
		Card->SetVisibility(ESlateVisibility::HitTestInvisible); // TickCard hides it when the drop is back in its pin
		return;
	}
	if (!CardGlass->IsVisible())
	{
		// Fresh start at the pin. If it was still closing, it carries on from where it is.
		const FVector2D Pin = FindCardPin();
		CardX.Snap(static_cast<float>(Pin.X));
		CardY.Snap(static_cast<float>(Pin.Y));
		CardHalfX.Snap(CardSeed);
		CardHalfY.Snap(CardSeed);
		Card->SetRenderOpacity(0.f);
	}
	Card->SetVisibility(ESlateVisibility::Visible);
	CardGlass->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTldmARScreen::TickCard(float DeltaTime)
{
	if (!CardGlass || !CardGlass->IsVisible())
	{
		return;
	}
	CardAge += DeltaTime;
	const FVector2D Pin = FindCardPin();
	FVector4 Drop(0.0, 0.0, 0.0, 0.0);

	if (bCardOpen)
	{
		// Heads for the place of the words, whatever their length. The first frame has no layout yet.
		const FGeometry& Page = GetCachedGeometry();
		const FGeometry& Words = Card->GetCachedGeometry();
		const FVector2D Size(Words.GetLocalSize());
		if (CardAge > DeltaTime * 1.5f && Size.X > 1.0 && Size.Y > 1.0)
		{
			const FVector2D Middle = FVector2D(Page.AbsoluteToLocal(Words.LocalToAbsolute(Size * 0.5))) - FVector2D(Page.GetLocalSize()) * 0.5;
			CardX.Target = static_cast<float>(Middle.X);
			CardY.Target = static_cast<float>(Middle.Y);
			CardHalfX.Target = static_cast<float>(Size.X * 0.5);
			CardHalfY.Target = static_cast<float>(Size.Y * 0.5);
		}
		// A second drop stays near the pin, trails after the card and is taken in.
		const float Left = FMath::Clamp(1.f - CardAge / 0.24f, 0.f, 1.f);
		const FVector2D Trail = FMath::Lerp(Pin, FVector2D(CardX.Value, CardY.Value), 0.25 * (1.0 - Left));
		Drop = FVector4(Trail.X, Trail.Y, CardSeed * 1.2 * Left, 120.0 * Left);
		// The words appear only once the glass is almost as large as they are, so none show outside it.
		const float Filled = FMath::Min(CardHalfX.Value / FMath::Max(CardHalfX.Target, 1.f), CardHalfY.Value / FMath::Max(CardHalfY.Target, 1.f));
		const float WordAlpha = CardAge > 0.10f ? FMath::Clamp((Filled - 0.90f) / 0.10f, 0.f, 1.f) : 0.f;
		Card->SetRenderOpacity(FMath::Max(Card->GetRenderOpacity(), WordAlpha));
	}
	else
	{
		CardX.Target = static_cast<float>(Pin.X);
		CardY.Target = static_cast<float>(Pin.Y);
		CardHalfX.Target = CardSeed;
		CardHalfY.Target = CardSeed;
		Card->SetRenderOpacity(FMath::Min(Card->GetRenderOpacity(), 1.f - FMath::Clamp(CardAge / 0.10f, 0.f, 1.f)));
	}

	const float Response = bCardOpen ? 0.35f : 0.30f;
	const float Damping = bCardOpen ? 0.75f : 0.95f;
	CardX.Step(Response, Damping, DeltaTime);
	CardY.Step(Response, Damping, DeltaTime);
	CardHalfX.Step(Response, Damping, DeltaTime);
	CardHalfY.Step(Response, Damping, DeltaTime);

	const float HalfX = FMath::Max(CardHalfX.Value, 4.f);
	const float HalfY = FMath::Max(CardHalfY.Value, 4.f);
	const bool bHome = !bCardOpen && (CardAge > 0.6f || FMath::Max(HalfX, HalfY) < CardSeed * 1.25f);
	if (bHome)
	{
		CardGlass->SetVisibility(ESlateVisibility::Collapsed);
		Card->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	CardGlass->SetRenderOpacity(bCardOpen ? FMath::Clamp(CardAge / 0.06f, 0.f, 1.f)
		: FMath::Clamp((FMath::Max(HalfX, HalfY) - CardSeed) / 40.f, 0.f, 1.f));
	if (FTldmGlassPiece* Piece = FindGlass(CardGlass))
	{
		Piece->Shape = FVector4(CardX.Value, CardY.Value, HalfX, HalfY);
		Piece->Drop = Drop;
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
	if (bCardOpen && Card->IsVisible()) { Lowest = EdgeOf(Card, 0.f); }
	else if (SheetArea->IsVisible()) { Lowest = EdgeOf(SheetArea, 0.f); }
	else if (ModeStack->IsVisible()) { Lowest = EdgeOf(ModeStack, 0.f); }
	if (bToolsOpen && ToolsColumn->IsVisible()) { Lowest = FMath::Min(Lowest, EdgeOf(ToolsColumn, 0.f)); }
	PinLayer->Covered = FMargin(ScreenEdge, EdgeOf(TopArea, 1.f), ScreenEdge, FMath::Max(Height - Lowest, 0.f));

	if (Height > 0.f)
	{
		if (CommandRow->IsVisible()) { Lowest = FMath::Min(Lowest, EdgeOf(CommandRow, 0.f)); }
		GetAppController()->SetCoveredView(PinLayer->Covered.Top / Height, FMath::Clamp((Height - Lowest) / Height, 0.f, 0.6f));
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
		RefreshTip();
		RefreshSheet(Sheet);
		UpdateActions();
		UpdateSimulation(InDeltaTime);
		UpdateHud();
		TickPins(Sheet);
		// Before the parent's tick, which sends the glass values to the material.
		TickModeSwitch(InDeltaTime);
		TickCard(InDeltaTime);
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
		Button->SetBackgroundColor(bOn ? TldmColors::White(0.92f) : TldmColors::Clear());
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
	ThrottleText->SetText(FText::FromString(Percent > 0 ? FString::Printf(TEXT("%d%%"), Percent) : FString(TEXT("Stop"))));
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
