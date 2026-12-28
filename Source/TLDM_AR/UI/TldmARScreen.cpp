#include "UI/TldmARScreen.h"
#include "UI/TldmTouchPad.h"
#include "UI/TldmGestureLayer.h"
#include "AR/TldmColors.h"
#include "AR/TldmARManager.h"
#include "AR/TldmExhibitActor.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmProgress.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/SafeZone.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Blueprint/WidgetLayoutLibrary.h"

namespace
{
	constexpr float MaxHelmAngle = 120.f;
	constexpr float ThrottleTrackHeight = 300.f;
	constexpr float ThrottleFillMax = 280.f;
	constexpr float ModeBarHeight = 132.f;
	constexpr float HelmSize = 250.f;
	constexpr float AboveBar = -(24.f + ModeBarHeight + 18.f);
	constexpr float CardRadius = 30.f;
	constexpr float CardSeed = 22.f;    // size of the drop the card grows from, about the size of a pin
	constexpr float ModeInsetX = 8.f;
	constexpr float ModeInsetY = 10.f;
	constexpr float PanelTop = 236.f;   // below the top bar and the hint pill

	FString FormatClock(float Seconds)
	{
		const int32 Whole = FMath::CeilToInt(FMath::Max(0.f, Seconds));
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}

	const TCHAR* ActionIconName(ETldmAction Action, bool bPlane)
	{
		switch (Action)
		{
		case ETldmAction::Rotor:   return bPlane ? TEXT("engine") : TEXT("rotor");
		case ETldmAction::Flaps:   return TEXT("flaps");
		case ETldmAction::TakeOff: return TEXT("takeoff");
		case ETldmAction::Radar:   return TEXT("radar");
		case ETldmAction::Sonar:   return TEXT("sonar");
		case ETldmAction::Patrol:  return TEXT("patrol");
		}
		return TEXT("interact");
	}

	FLinearColor CyanGlass() { return TldmColors::Cyan().CopyWithNewOpacity(0.85f); }
	FLinearColor NoTint() { return FLinearColor(0.f, 0.f, 0.f, 0.f); }

	/** Brass behind white words: darker than the brass of the pages, because the scene shines through the glass here. */
	FLinearColor BrassUnderWords() { return FLinearColor(FColor(134, 103, 58)).CopyWithNewOpacity(0.9f); }

	/** Dark backing for a label that has no panel of its own. It keeps the words readable over grass, deck and paint. */
	FLinearColor LabelBacking() { return FLinearColor(FColor(10, 20, 32)).CopyWithNewOpacity(0.78f); }
	const FMargin LabelPadding(9.f, 3.f);
	constexpr float LabelRadius = 12.f;
	UWidget* LetTouchesThrough(UWidget* Widget)
	{
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Widget;
	}

	/** Text drawn straight over the camera feed needs a shadow to stay legible (XR heuristic 7). */
	void AddShadow(UTextBlock* Text)
	{
		Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.75f));
	}
}

// ---------------------------------------------------------------------------
// Build
// ---------------------------------------------------------------------------

void UTldmARScreen::BuildUI(UCanvasPanel* Root)
{
	// Empty areas must let touches through to the gesture layer underneath.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// Gesture layer first, so it sits behind every HUD element and only gets touches on empty screen.
	UTldmGestureLayer* Gestures = CreateWidget<UTldmGestureLayer>(this, UTldmGestureLayer::StaticClass());
	Gestures->SetController(GetAppController());
	AddToCanvas(Root, Gestures, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	// The scene is copied once, before any control is drawn, and all glass on this page reads that copy.
	AddBackdropCapture(Root);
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

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Safe->AddChild(Canvas);

	BuildOperatePanel(Canvas);
	BuildMissionPanel(Canvas);
	BuildExplorePanel(Canvas);
	BuildTopBar(Canvas);
	BuildLevelPanel(Canvas);
	BuildCoachAndHint(Canvas);
	BuildFloatingButtons(Canvas);
	BuildModeSwitch(Canvas);
	BuildDriftCard(Canvas);

	OnModeChanged();
}

void UTldmARScreen::BuildTopBar(UCanvasPanel* Canvas)
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;

	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeSizeBox(MakeInsetIcon(TEXT("back"), 40.f, 40.f, [PC]() { if (PC) { PC->GoBack(); } }), 80.f, 80.f));

	// Exhibit name above a live status line.
	BadgeDot = MakeBox(TldmColors::Brass(), 7.f, FMargin(0.f));
	BadgeText = MakeText(TEXT(""), 19, TldmColors::White(0.85f), false, false);
	UHorizontalBox* Status = MakeHBox();
	AddH(Status, MakeSizeBox(BadgeDot, 14.f, 14.f));
	AddH(Status, BadgeText, FMargin(10.f, 0.f, 0.f, 0.f));

	UVerticalBox* Titles = MakeVBox();
	AddV(Titles, MakeText(Exhibit ? Exhibit->GetShortName() : FString(), 25, TldmColors::White(), true, false));
	AddV(Titles, Status, FMargin(0.f, 4.f, 0.f, 0.f));
	AddH(Row, Titles, FMargin(18.f, 0.f, 0.f, 0.f), true);

	// This vehicle's own points. They unlock this vehicle's skins.
	PointsText = MakeText(TEXT("0 pts"), 21, TldmColors::White(), true, false, ETextJustify::Center);
	AddH(Row, MakeLiquidGlass(PointsText, 999.f, FMargin(18.f, 8.f), ETldmGlassKind::Inset, true), FMargin(12.f, 0.f, 0.f, 0.f));

	AddToCanvas(Canvas, MakeLiquidGlass(Row, 999.f, FMargin(14.f, 12.f, 24.f, 12.f), ETldmGlassKind::Control, true),
		FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(24.f, 20.f, 24.f, 104.f));
}

void UTldmARScreen::BuildCoachAndHint(UCanvasPanel* Canvas)
{
	// Camera coaching overlay (XR heuristic 1: visibility of tracking status).
	UVerticalBox* Coach = MakeVBox();
	if (UWidget* Icon = MakeIconBadge(TEXT("camera"), 44.f, 84.f, 42.f, TldmColors::White(0.12f), TldmColors::Amber()))
	{
		AddV(Coach, Icon, FMargin(0.f, 0.f, 0.f, 14.f), HAlign_Center);
	}
	CoachTitle = MakeText(TEXT("Scan the surface"), 32, TldmColors::White(), true, false, ETextJustify::Center);
	CoachBody = MakeText(TEXT("Move your phone slowly over a well lit table or floor until the ring turns cyan."),
		22, TldmColors::White(0.85f), false, true, ETextJustify::Center);
	CoachDots = MakeText(TEXT("O   o   o"), 26, TldmColors::Amber(), true, false, ETextJustify::Center);
	AddV(Coach, CoachTitle, FMargin(0.f), HAlign_Center);
	AddV(Coach, MakeSizeBox(CoachBody, 500.f, 0.f), FMargin(0.f, 10.f, 0.f, 14.f), HAlign_Center);
	AddV(Coach, CoachDots, FMargin(0.f), HAlign_Center);
	UWidget* CoachBox = MakeLiquidGlass(Coach, 34.f, FMargin(40.f, 32.f), ETldmGlassKind::Panel, true);
	CoachBox->SetVisibility(ESlateVisibility::Collapsed); // Shown by UpdateStatus.
	CoachPanel = CoachBox;
	AddToCanvas(Canvas, CoachBox, FAnchors(0.5f, 0.62f), FMargin(0.f), FVector2D(0.5f, 0.5f), true);

	// The strip spans the screen width with centred text, so long hints and toasts wrap instead of running off the screen.
	// (A centred pill re-wrapped to its previous, narrower width each time the text changed.)
	HintText = MakeText(TEXT(""), 21, TldmColors::White(), false, true, ETextJustify::Center);
	UWidget* Hint = MakeLiquidGlass(HintText, 28.f, FMargin(24.f, 10.f), ETldmGlassKind::Panel, true);
	Hint->SetVisibility(ESlateVisibility::Collapsed); // Shown by UpdateStatus.
	HintBox = Hint;
	AddToCanvas(Canvas, Hint, FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(24.f, 144.f, 24.f, 0.f), FVector2D(0.f, 0.f), true);
}

void UTldmARScreen::BuildDriftCard(UCanvasPanel* Canvas)
{
	// Asked, never forced: the visitor may have turned away on purpose (XR heuristic 3, user control).
	ATldmPlayerController* PC = GetAppController();
	UVerticalBox* Body = MakeVBox();
	AddV(Body, MakeText(TEXT("Model drifted. Reset?"), 28, TldmColors::White(), true, false, ETextJustify::Center), FMargin(0.f), HAlign_Center);
	AddV(Body, MakeSizeBox(MakeText(TEXT("It moved away from the surface or out of view. Reset clears it so you can place it again."),
		20, TldmColors::White(0.85f), false, true, ETextJustify::Center), 480.f, 0.f), FMargin(0.f, 10.f, 0.f, 16.f), HAlign_Center);
	UHorizontalBox* Buttons = MakeHBox();
	AddH(Buttons, MakeHudButton(TEXT("Reset"), BrassUnderWords(), TldmColors::White(), [PC]() { if (PC) { PC->AcceptDriftReset(); } }));
	AddH(Buttons, MakeHudButton(TEXT("Keep"), NoTint(), TldmColors::White(), [PC]() { if (PC) { PC->DismissDriftPrompt(); } }),
		FMargin(12.f, 0.f, 0.f, 0.f));
	AddV(Body, Buttons, FMargin(0.f), HAlign_Center);
	UWidget* Card = MakeLiquidGlass(Body, 30.f, FMargin(32.f, 24.f), ETldmGlassKind::Panel, true);
	Card->SetVisibility(ESlateVisibility::Collapsed); // shown by UpdateStatus
	DriftCard = Card;
	AddToCanvas(Canvas, Card, FAnchors(0.5f, 0.45f), FMargin(0.f), FVector2D(0.5f, 0.5f), true);
}

void UTldmARScreen::BuildFloatingButtons(UCanvasPanel* Canvas)
{
	// Right edge, vertically centred: clear of both the Explore and the Operate controls.
	FloatingColumn = MakeVBox();
	FloatingColumn->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	// Hung from its top edge, so a skin name of two lines grows downward and the buttons stay put.
	AddToCanvas(Canvas, FloatingColumn, FAnchors(1.f, 0.42f), FMargin(-24.f, -221.f, 0.f, 0.f), FVector2D(1.f, 0.f), true);
}

void UTldmARScreen::BuildExplorePanel(UCanvasPanel* Canvas)
{
	ATldmPlayerController* PC = GetAppController();

	InfoTitle = MakeText(TEXT(""), 30, TldmColors::White(), true);
	InfoBody = MakeText(TEXT(""), 22, TldmColors::White(0.9f));
	InfoPage = MakeText(TEXT(""), 21, TldmColors::Cyan(), true, false, ETextJustify::Center);

	UHorizontalBox* Head = MakeHBox();
	UVerticalBox* HeadText = MakeVBox();
	AddV(HeadText, MakeText(TEXT("INTERPRETIVE OVERLAY"), 16, TldmColors::BrassOnGlass(), true, false));
	AddV(HeadText, InfoTitle, FMargin(0.f, 4.f, 0.f, 0.f));
	AddH(Head, HeadText, FMargin(0.f), true, VAlign_Top);
	UWidget* Close = MakeInsetIcon(TEXT("close"), 34.f, 36.f,
		[PC]() { if (PC) { PC->ClearHotspot(); } }); // in Discover this moves on to the next part
	AddH(Head, MakeSizeBox(Close, 72.f, 72.f), FMargin(16.f, 0.f, 0.f, 0.f), false, VAlign_Top);

	// Level 1 pagination steps through every hotspot, without hunting for the next pin.
	UHorizontalBox* Nav = MakeHBox();
	AddH(Nav, MakeSizeBox(MakeInsetIcon(TEXT("prev"), 42.f, 36.f, [this]() { StepHotspot(-1); }), 110.f, 72.f));
	AddH(Nav, InfoPage, FMargin(0.f), true);
	AddH(Nav, MakeSizeBox(MakeInsetIcon(TEXT("next"), 42.f, 36.f, [this]() { StepHotspot(1); }), 110.f, 72.f));

	InfoNav = Nav;
	QuizArea = MakeVBox();

	UVerticalBox* Body = MakeVBox();
	AddV(Body, Head);
	AddV(Body, InfoBody, FMargin(0.f, 12.f, 0.f, 0.f));
	AddV(Body, QuizArea, FMargin(0.f, 16.f, 0.f, 18.f));
	AddV(Body, Nav);

	// The words sit in a clear box. Their glass is drawn by CardGlass, which can reach from the pin to the card.
	UWidget* Card = CardGlass ? MakeBox(TldmColors::Clear(), 0.f, FMargin(28.f, 24.f), Body)
		: MakeGlass(Body, CardRadius, FMargin(28.f, 24.f), true);
	Card->SetVisibility(ESlateVisibility::Collapsed); // shown by SetCardOpen
	InfoCard = Card;
	AddToCanvas(Canvas, Card, FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(24.f, AboveBar, 24.f, 0.f), FVector2D(0.f, 1.f), true);

	ActionRow = MakeHBox();
	ActionRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToCanvas(Canvas, ActionRow, FAnchors(0.5f, 1.f), FMargin(0.f, AboveBar, 0.f, 0.f), FVector2D(0.5f, 1.f), true);
}

FMargin UTldmARScreen::GetMissionClearInsets()
{
	constexpr float RunningCardHeight = 130.f; // mission card while running: title line and up to two lines of step text
	constexpr float ControlLabels = 90.f;      // the labels above and below the throttle track
	constexpr float FloatingButtons = 150.f;   // Camera, Reset and Skin buttons down the right edge
	return FMargin(24.f, PanelTop + RunningCardHeight, FloatingButtons, -AboveBar + ThrottleTrackHeight + ControlLabels);
}

void UTldmARScreen::BuildOperatePanel(UCanvasPanel* Canvas)
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;

	OperateLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	OperateLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToCanvas(Canvas, OperateLayer, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	// ---- Status banner ---------------------------------------------------------
	SimTitle = MakeText(FString::Printf(TEXT("OPERATING  |  %s"), Exhibit ? *Exhibit->GetShortName().ToUpper() : TEXT("")),
		20, TldmColors::White(), true, false);
	SimStats = MakeText(TEXT(""), 20, TldmColors::Cyan(), true, false, ETextJustify::Right);
	UHorizontalBox* Banner = MakeHBox();
	AddH(Banner, SimTitle, FMargin(0.f), true);
	AddH(Banner, SimStats);
	UWidget* BannerBox = MakeLiquidGlass(Banner, 24.f, FMargin(24.f, 14.f), ETldmGlassKind::Panel, true);
	BannerBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddToCanvas(OperateLayer, BannerBox, FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(24.f, 140.f, 24.f, 70.f));

	// ---- Throttle (left thumb) -------------------------------------------------
	UOverlay* Track = MakeOverlay();
	AddToOverlay(Track, MakeLiquidGlass(nullptr, 26.f, FMargin(0.f), ETldmGlassKind::Control, true), HAlign_Fill, VAlign_Fill);
	TWeakObjectPtr<UWidget> WeakTrack(Track);
	ThrottleFill = MakeSizeBox(MakeBox(BrassGlass(), 18.f, FMargin(0.f)), 0.f, 0.f);
	ThrottleFill->SetHeightOverride(1.f);
	AddToOverlay(Track, ThrottleFill, HAlign_Fill, VAlign_Bottom, FMargin(10.f));
	for (int32 i = 1; i < 4; ++i) // Notch marks at 25 % steps.
	{
		const float FromBottom = 10.f + ThrottleFillMax * (i * 0.25f);
		AddToOverlay(Track, MakeSizeBox(MakeBox(TldmColors::White(0.35f), 0.f, FMargin(0.f)), 0.f, 2.f), HAlign_Fill, VAlign_Bottom,
			FMargin(22.f, 0.f, 22.f, FromBottom));
	}
	UTldmTouchPad* ThrottlePad = MakeTouchPad();
	ThrottlePad->OnPad = [this, PC, WeakTrack](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		// The lever swells slightly while held and bounces when let go.
		if (Event == ETldmPadEvent::Pressed)
		{
			SetSpringTarget(WeakTrack.Get(), FVector2D(1.06f, 1.03f));
		}
		else if (Event == ETldmPadEvent::Released)
		{
			SetSpringTarget(WeakTrack.Get(), FVector2D(1.f, 1.f));
			KickSpring(WeakTrack.Get(), FVector2D(-0.8f, 0.6f));
		}
		const float Raw = 1.f - FMath::Clamp(static_cast<float>(Local.Y) / FMath::Max(1.f, static_cast<float>(Size.Y)), 0.f, 1.f);
		if (Event == ETldmPadEvent::Pressed && PC && PC->GetPlacedExhibit())
		{
			PC->GetPlacedExhibit()->SetAutoPatrol(false); // Touching the throttle takes manual control.
		}
		// Notched lever: snaps to the nearest quarter on release.
		SetThrottle(Event == ETldmPadEvent::Released ? FMath::RoundToFloat(ThrottleValue * 4.f) / 4.f : Raw);
	};
	AddToOverlay(Track, ThrottlePad, HAlign_Fill, VAlign_Fill);

	ThrottleText = MakeText(TEXT("STOP"), 21, TldmColors::White(), true, false, ETextJustify::Center);
	AddShadow(ThrottleText);
	UTextBlock* ThrottleLabel = MakeText(TEXT("THROTTLE"), 17, TldmColors::BrassOnGlass(), true, false, ETextJustify::Center);
	AddShadow(ThrottleLabel);
	UVerticalBox* ThrottleCol = MakeVBox();
	AddV(ThrottleCol, LetTouchesThrough(MakeBox(LabelBacking(), LabelRadius, LabelPadding, ThrottleLabel)), FMargin(0.f, 0.f, 0.f, 7.f), HAlign_Center);
	AddV(ThrottleCol, MakeSizeBox(Track, 110.f, ThrottleTrackHeight), FMargin(0.f), HAlign_Center);
	AddV(ThrottleCol, LetTouchesThrough(MakeBox(LabelBacking(), LabelRadius, LabelPadding, ThrottleText)), FMargin(0.f, 7.f, 0.f, 0.f), HAlign_Center);
	AddToCanvas(OperateLayer, ThrottleCol, FAnchors(0.f, 1.f), FMargin(28.f, AboveBar, 0.f, 0.f), FVector2D(0.f, 1.f), true);

	// ---- Helm (right thumb) ------------------------------------------------------
	UOverlay* Spokes = MakeOverlay();
	AddToOverlay(Spokes, MakeSizeBox(MakeBox(TldmColors::Brass(), 7.f, FMargin(0.f)), 14.f, HelmSize - 30.f), HAlign_Center, VAlign_Center);
	AddToOverlay(Spokes, MakeSizeBox(MakeBox(TldmColors::Brass(), 7.f, FMargin(0.f)), HelmSize - 30.f, 14.f), HAlign_Center, VAlign_Center);
	AddToOverlay(Spokes, MakeSizeBox(MakeBox(TldmColors::BrassDark(), 38.f, FMargin(0.f)), 76.f, 76.f), HAlign_Center, VAlign_Center);
	AddToOverlay(Spokes, MakeSizeBox(MakeBox(TldmColors::Cyan(), 10.f, FMargin(0.f)), 20.f, 20.f), HAlign_Center, VAlign_Top, FMargin(0.f, 14.f, 0.f, 0.f));
	UBorder* Wheel = MakeOutlineBox(CardGlass ? TldmColors::Clear() : TldmColors::Glass(0.7f), TldmColors::Brass(), HelmSize * 0.5f, FMargin(0.f), Spokes);
	HelmWheel = Wheel;

	UOverlay* HelmStack = MakeOverlay();
	if (CardGlass)
	{
		AddToOverlay(HelmStack, MakeLiquidGlass(nullptr, 999.f, FMargin(0.f), ETldmGlassKind::Control, true), HAlign_Fill, VAlign_Fill);
	}
	AddToOverlay(HelmStack, Wheel, HAlign_Fill, VAlign_Fill);
	TWeakObjectPtr<UWidget> WeakHelm(HelmStack);
	UTldmTouchPad* HelmPad = MakeTouchPad();
	HelmPad->OnPad = [this, WeakHelm](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		// Scale lives on the stack, not the wheel, so it never fights the wheel's rotation.
		if (Event == ETldmPadEvent::Pressed)
		{
			SetSpringTarget(WeakHelm.Get(), FVector2D(1.05f, 1.05f));
		}
		else if (Event == ETldmPadEvent::Released)
		{
			SetSpringTarget(WeakHelm.Get(), FVector2D(1.f, 1.f));
			KickSpring(WeakHelm.Get(), FVector2D(-0.9f, -0.9f));
		}
		const FVector2D FromCenter = Local - Size * 0.5f;
		const float PointerAngle = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(FromCenter.Y, FromCenter.X)));
		switch (Event)
		{
		case ETldmPadEvent::Pressed:
			bHelmHeld = true;
			HelmGrabAngle = PointerAngle;
			HelmStartAngle = HelmAngle;
			break;
		case ETldmPadEvent::Moved:
			HelmAngle = FMath::Clamp(HelmStartAngle + FMath::FindDeltaAngleDegrees(HelmGrabAngle, PointerAngle), -MaxHelmAngle, MaxHelmAngle);
			break;
		case ETldmPadEvent::Released:
			bHelmHeld = false; // Springs back to midships in UpdateSimulation.
			break;
		}
	};
	AddToOverlay(HelmStack, HelmPad, HAlign_Fill, VAlign_Fill);

	RudderText = MakeText(TEXT("Midships"), 19, TldmColors::White(), true, false, ETextJustify::Center);
	AddShadow(RudderText);
	UTextBlock* HelmLabel = MakeText(TEXT("HELM"), 17, TldmColors::BrassOnGlass(), true, false, ETextJustify::Center);
	AddShadow(HelmLabel);
	UVerticalBox* HelmCol = MakeVBox();
	AddV(HelmCol, LetTouchesThrough(MakeBox(LabelBacking(), LabelRadius, LabelPadding, HelmLabel)), FMargin(0.f, 0.f, 0.f, 7.f), HAlign_Center);
	AddV(HelmCol, MakeSizeBox(HelmStack, HelmSize, HelmSize), FMargin(0.f), HAlign_Center);
	AddV(HelmCol, LetTouchesThrough(MakeBox(LabelBacking(), LabelRadius, LabelPadding, RudderText)), FMargin(0.f, 7.f, 0.f, 0.f), HAlign_Center);
	AddToCanvas(OperateLayer, HelmCol, FAnchors(1.f, 1.f), FMargin(-28.f, AboveBar, 0.f, 0.f), FVector2D(1.f, 1.f), true);

	// ---- Mechanical triggers (centre, between the thumbs) -------------------------
	SimTriggers = MakeVBox();
	SimTriggers->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToCanvas(OperateLayer, SimTriggers, FAnchors(0.5f, 1.f), FMargin(0.f, AboveBar - 20.f, 0.f, 0.f), FVector2D(0.5f, 1.f), true);
}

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

UWidget* UTldmARScreen::MakeInsetIcon(const FString& Icon, float IconSize, float Radius, TFunction<void()> OnClick)
{
	UButton* Button = MakeIconButton(Icon, TEXT(""), 0, IconSize, TldmColors::Clear(), TldmColors::White(), FMargin(0.f), Radius, MoveTemp(OnClick));
	return MakeLiquid(MakeLiquidGlass(Button, Radius, FMargin(0.f), ETldmGlassKind::Inset, true), Button);
}

void UTldmARScreen::BuildModeSwitch(UCanvasPanel* Canvas)
{
	// Same bar as the one on the main pages: one touch surface, and a pill that lifts into a lens.
	ModeLens.Count = ModeCount;
	UHorizontalBox* Row = MakeHBox();
	for (const FModeItem& Item : ModeItems)
	{
		UHorizontalBox* Content = MakeHBox();
		UImage* Icon = MakeIcon(Item.Icon, 40.f, FLinearColor::White); // coloured in RefreshModeSwitch
		UTextBlock* Label = MakeText(Item.Label, 23, TldmColors::White(), true, false);
		if (Icon) { AddH(Content, Icon, FMargin(0.f, 0.f, 12.f, 0.f)); }
		AddH(Content, Label);
		UBorder* Fill = MakeBox(FLinearColor::White, 999.f, FMargin(0.f));
		Fill->SetBrushColor(TldmColors::Clear());
		Fill->SetHorizontalAlignment(HAlign_Center); // before the content: a border hands these to its slot when it is filled
		Fill->SetVerticalAlignment(VAlign_Center);
		Fill->SetContent(Content);
		AddH(Row, Fill, FMargin(ModeInsetX, ModeInsetY), true, VAlign_Fill);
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
	AddToCanvas(Canvas, Stack, FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(24.f, -24.f, 24.f, ModeBarHeight), FVector2D(0.f, 1.f));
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
	RefreshModeSwitch();
}

void UTldmARScreen::TickModeSwitch(float DeltaTime)
{
	if (!ModeGlass)
	{
		return;
	}
	ModeLens.SetWidth(static_cast<float>(ModeGlass->GetCachedGeometry().GetLocalSize().X));
	ModeLens.Tick(DeltaTime);
	if (FTldmGlassPiece* Piece = FindGlass(ModeGlass))
	{
		Piece->Lens = ModeLens.GetRect(ModeBarHeight, ModeInsetX, ModeInsetY);
		Piece->LensLift = ModeLens.Lift.Value;
		Piece->LensTint = BrassUnderWords();
		Piece->Glow = ModeLens.Glow;
		Piece->Touch = ModeLens.Touch;
	}
}

// ---------------------------------------------------------------------------
// Hotspot card
// ---------------------------------------------------------------------------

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
	ATldmPlayerController* PC = GetAppController();
	if (bOpen && PC)
	{
		CardHotspot = PC->GetSelectedHotspot(); // the arrows can change it while the card is open
	}
	if (!CardGlass)
	{
		ShowPanel(InfoCard, bOpen, ESlateVisibility::Visible);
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
		InfoCard->SetVisibility(ESlateVisibility::HitTestInvisible); // TickCard hides it when the drop is back in its pin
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
		InfoCard->SetRenderOpacity(0.f);
	}
	InfoCard->SetVisibility(ESlateVisibility::Visible);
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
		const FGeometry& Words = InfoCard->GetCachedGeometry();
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
		InfoCard->SetRenderOpacity(FMath::Max(InfoCard->GetRenderOpacity(), WordAlpha));
	}
	else
	{
		CardX.Target = static_cast<float>(Pin.X);
		CardY.Target = static_cast<float>(Pin.Y);
		CardHalfX.Target = CardSeed;
		CardHalfY.Target = CardSeed;
		InfoCard->SetRenderOpacity(FMath::Min(InfoCard->GetRenderOpacity(), 1.f - FMath::Clamp(CardAge / 0.10f, 0.f, 1.f)));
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
		InfoCard->SetVisibility(ESlateVisibility::Collapsed);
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
// Dynamic content
// ---------------------------------------------------------------------------

void UTldmARScreen::RefreshModeSwitch()
{
	ATldmPlayerController* PC = GetAppController();
	const bool bCanOperate = PC && PC->HasPlacedExhibit();
	if (PC && !ModeLens.bPressed && ModeLens.Index != IndexOfMode(PC->GetMode()))
	{
		ModeLens.Select(IndexOfMode(PC->GetMode()));
	}
	for (int32 i = 0; i < ModeLabels.Num(); ++i)
	{
		const bool bActive = (i == ModeLens.Index);
		const bool bDimmed = (ModeItems[i].Mode == ETldmARMode::Operate && !bCanOperate);
		const FLinearColor Color = bActive ? TldmColors::White() : (bDimmed ? TldmColors::White(0.45f) : TldmColors::White(0.9f));
		ModeLabels[i]->SetColorAndOpacity(FSlateColor(Color));
		if (ModeIcons[i]) { ModeIcons[i]->SetColorAndOpacity(Color); }
		ModeFills[i]->SetBrushColor(bActive && !CardGlass ? TldmColors::Brass() : TldmColors::Clear());
	}
}

void UTldmARScreen::RebuildFloatingButtons()
{
	if (!FloatingColumn)
	{
		return;
	}
	FloatingColumn->ClearChildren();
	AddV(FloatingColumn, LetTouchesThrough(MakeSpacer(150.f, 0.f))); // wider than any label, so the buttons stay put
	ATldmPlayerController* PC = GetAppController();
	const bool bCameraOn = PC && PC->IsCameraOn();

	auto AddRound = [this](const FString& Icon, const FString& Label, float Size, const FLinearColor& Tint,
		const FLinearColor& Foreground, TFunction<void()> OnClick)
	{
		// The round button sits on a glass disc; the whole disc lifts and stretches under the thumb.
		UButton* Button = MakeIconButton(Icon, TEXT(""), 0, Size * 0.46f, TldmColors::Clear(), Foreground, FMargin(0.f), Size * 0.5f, MoveTemp(OnClick));
		UWidget* Disc = MakeLiquidGlass(Button, Size * 0.5f, FMargin(0.f), ETldmGlassKind::Control, true, Tint);
		// A long skin name takes one line per word, so the backing stays as narrow as the words.
		const FString Lines = Label.Len() > 11 ? Label.Replace(TEXT(" "), TEXT("\n")) : Label;
		UTextBlock* Text = MakeText(Lines, 17, TldmColors::White(), true, false, ETextJustify::Center);
		AddShadow(Text);
		AddV(FloatingColumn, MakeSizeBox(MakeLiquid(Disc, Button), Size, Size), FMargin(0.f), HAlign_Center);
		AddV(FloatingColumn, LetTouchesThrough(MakeBox(LabelBacking(), LabelRadius, LabelPadding, Text)), FMargin(0.f, 5.f, 0.f, 18.f), HAlign_Center);
	};

	// Camera: cyan when live, so the state is visible at a glance.
	AddRound(bCameraOn ? TEXT("camera") : TEXT("camera_off"), bCameraOn ? TEXT("Camera on") : TEXT("Camera"),
		104.f, bCameraOn ? CyanGlass() : NoTint(), bCameraOn ? TldmColors::OnAccent() : TldmColors::White(),
		[PC]() { if (PC) { PC->ToggleCamera(); } });
	AddRound(TEXT("reset"), TEXT("Reset"), 84.f, NoTint(), TldmColors::White(),
		[PC]() { if (PC) { PC->ResetView(); } });
	// Skin: each tap switches to this vehicle's next unlocked skin, straight on the placed model.
	// The label names the skin in use, so the visitor always sees which one is on.
	const FTldmSkin* Skin = PC ? PC->GetSelectedSkin() : nullptr;
	AddRound(TEXT("palette"), Skin ? Skin->Name : FString(TEXT("Skin")), 84.f, NoTint(), TldmColors::White(),
		[PC]() { if (PC) { PC->CycleSkin(); } });
}

void UTldmARScreen::RebuildActions(UPanelWidget* Container, bool bVertical, bool bIncludePatrol)
{
	ActionGlass.Reset();
	ActionButtons.Reset();
	ActionLabels.Reset();
	ActionIcons.Reset();
	ActionTypes.Reset();
	if (ActionRow) { ActionRow->ClearChildren(); }
	if (SimTriggers) { SimTriggers->ClearChildren(); }

	ATldmPlayerController* PC = GetAppController();
	ATldmExhibitActor* Exhibit = PC ? PC->GetPlacedExhibit() : nullptr;
	if (!Exhibit || !Container)
	{
		return;
	}

	TArray<ETldmAction> Actions = Exhibit->GetAvailableActions();
	if (!bIncludePatrol)
	{
		Actions.Remove(ETldmAction::Patrol); // Patrol is a driving mode, so it lives in Operate.
	}
	// Three buttons in one row need to be more compact to fit a phone's width.
	const bool bCompact = !bVertical && Actions.Num() > 2;
	// The column in Command has a fixed width, so its words are smaller too: "Start engines" has to fit.
	const bool bSmall = bCompact || bVertical;
	const int32 FontSize = bSmall ? 19 : 21;
	const float IconSize = bSmall ? 30.f : 36.f;
	const FMargin ButtonPadding = bVertical ? FMargin(12.f, 21.f) : (bCompact ? FMargin(16.f, 16.f) : FMargin(24.f, 18.f));

	for (const ETldmAction Action : Actions)
	{
		UTextBlock* Label = MakeText(Exhibit->GetActionLabel(Action, false), FontSize, TldmColors::White(), true, false, ETextJustify::Center);
		UImage* ActionIcon = MakeIcon(ActionIconName(Action, Exhibit->IsPlane()), IconSize, TldmColors::White());
		UHorizontalBox* Content = MakeHBox();
		if (ActionIcon) { AddH(Content, ActionIcon, FMargin(0.f, 0.f, 10.f, 0.f)); }
		AddH(Content, Label);
		// White brush tinted per state in UpdateActionButtons, so labels and colours update without rebuilding.
		UButton* Button = MakeButton(Content, TldmColors::White(), 999.f, ButtonPadding,
			[this, PC, Action]()
			{
				if (PC) { PC->TriggerAction(Action); }
				UpdateActionButtons();
			});
		if (UButtonSlot* ContentSlot = Cast<UButtonSlot>(Content->Slot))
		{
			ContentSlot->SetHorizontalAlignment(HAlign_Center);
		}
		ActionButtons.Add(Button);
		ActionLabels.Add(Label);
		ActionIcons.Add(ActionIcon);
		ActionTypes.Add(Action);

		// Inactive buttons are clear, so the glass behind them shows; active ones fill cyan.
		UWidget* Glass = MakeLiquidGlass(Button, 999.f, FMargin(0.f), ETldmGlassKind::Control, true);
		ActionGlass.Add(Glass);
		UWidget* Liquid = MakeLiquid(Glass, Button);
		if (bVertical)
		{
			AddV(Cast<UVerticalBox>(Container), MakeSizeBox(Liquid, 220.f, 0.f), FMargin(0.f, 0.f, 0.f, 12.f), HAlign_Center);
		}
		else
		{
			AddH(Cast<UHorizontalBox>(Container), Liquid, FMargin(bCompact ? 5.f : 8.f, 0.f));
		}
	}
	UpdateActionButtons();
}

void UTldmARScreen::OnModeChanged()
{
	ATldmPlayerController* PC = GetAppController();
	const ETldmARMode Mode = PC ? PC->GetMode() : ETldmARMode::Explore;

	RefreshModeSwitch();
	RebuildFloatingButtons();
	if (Mode == ETldmARMode::Operate)
	{
		SetThrottle(0.f);
		HelmAngle = 0.f;
		// No automatic patrol during a mission: the visitor has to steer.
		RebuildActions(SimTriggers, true, !(PC && PC->GetMissionRun().IsRunning()));
	}
	else
	{
		RebuildActions(ActionRow, false, false);
	}
	// Force the game panels to redraw for the new level.
	LevelPanelKey.Reset();
	MissionPanelKey.Reset();
	UpdateVisibility();
}

void UTldmARScreen::ShowHotspot(int32 Index)
{
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC ? PC->GetPlacedExhibit() : nullptr;
	if (!Exhibit || !Exhibit->GetData().Hotspots.IsValidIndex(Index) || !InfoTitle)
	{
		return;
	}
	const FTldmHotspot& Spot = Exhibit->GetData().Hotspots[Index];
	InfoTitle->SetText(FText::FromString(Spot.Title));
	InfoBody->SetText(FText::FromString(Spot.Body));
	InfoPage->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Index + 1, Exhibit->GetHotspotCount())));
	if (Index != QuizHotspot)
	{
		QuizHotspot = Index;
		// Level 2 goes straight to the question of the part just found. Level 1 has no question.
		QuizView = (PC->GetMode() == ETldmARMode::Discover) ? EQuizView::Asking : EQuizView::Closed;
	}
	RebuildQuizArea();
	UpdateVisibility();
}

void UTldmARScreen::HideHotspot()
{
	QuizView = EQuizView::Closed;
	QuizHotspot = INDEX_NONE;
	UpdateVisibility();
}

void UTldmARScreen::UpdateVisibility()
{
	ATldmPlayerController* PC = GetAppController();
	if (!PC || !OperateLayer || !InfoCard || !ActionRow)
	{
		return;
	}
	const bool bOperate = (PC->GetMode() == ETldmARMode::Operate);
	const bool bCard = PC->GetSelectedHotspot() != INDEX_NONE && PC->IsInspectMode();

	OperateLayer->SetVisibility(bOperate ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetCardOpen(bCard);
	ShowPanel(ActionRow, !bOperate && !bCard && PC->HasPlacedExhibit(), ESlateVisibility::SelfHitTestInvisible);
	if (MissionCard)
	{
		ShowPanel(MissionCard, bOperate && PC->HasMission(), ESlateVisibility::SelfHitTestInvisible);
	}
}

void UTldmARScreen::SetThrottle(float Value)
{
	ThrottleValue = FMath::Clamp(Value, 0.f, 1.f);
	if (ThrottleFill)
	{
		ThrottleFill->SetHeightOverride(FMath::Max(1.f, ThrottleValue * ThrottleFillMax));
	}
	if (ThrottleText)
	{
		const FString Label = ThrottleValue < 0.01f ? TEXT("STOP") : (ThrottleValue > 0.99f ? TEXT("FULL")
			: FString::Printf(TEXT("%d%%"), FMath::RoundToInt(ThrottleValue * 100.f)));
		ThrottleText->SetText(FText::FromString(Label));
	}
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void UTldmARScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	// Before the parent's tick, which sends the glass values to the material.
	TickModeSwitch(InDeltaTime);
	TickCard(InDeltaTime);
	Super::NativeTick(MyGeometry, InDeltaTime);
	Time += InDeltaTime;

	UpdateStatus(InDeltaTime);
	UpdateActionButtons();
	UpdateSimulation(InDeltaTime);
	RefreshPoints();
	RefreshLevelPanel();
	RefreshMissionPanel();
	UpdateMissionHud();
}

void UTldmARScreen::UpdateStatus(float DeltaTime)
{
	ATldmPlayerController* PC = GetAppController();
	if (!PC || !BadgeText)
	{
		return;
	}
	const ATldmARManager* AR = PC->GetARManager();
	const bool bCameraOn = PC->IsCameraOn();
	const ETldmTracking Tracking = (bCameraOn && AR) ? AR->GetTracking() : ETldmTracking::NotStarted;
	const ETldmARMode Mode = PC->GetMode();
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();
	const FTldmExhibit* Selected = PC->GetSelectedExhibit();

	// ---- Status line -------------------------------------------------------------
	if (Tracking != LastTracking || bCameraOn != bLastCameraOn)
	{
		LastTracking = Tracking;
		bLastCameraOn = bCameraOn;
		FString Label;
		FLinearColor DotColor = TldmColors::Amber();
		if (!bCameraOn)
		{
			const ETldmModelKind Kind = Selected ? Selected->GetKind() : ETldmModelKind::Helicopter;
			Label = Kind == ETldmModelKind::Ship ? TEXT("Virtual scene: naval harbour")
				: (Kind == ETldmModelKind::Plane ? TEXT("Virtual scene: jungle airstrip") : TEXT("Virtual scene: flight deck"));
			DotColor = TldmColors::Brass();
		}
		else
		{
			switch (Tracking)
			{
			case ETldmTracking::NotStarted:   Label = TEXT("Camera starting"); break;
			case ETldmTracking::Initializing: Label = TEXT("Camera starting"); break;
			case ETldmTracking::Scanning:     Label = TEXT("Scanning surface"); break;
			case ETldmTracking::Locked:       Label = TEXT("Surface locked"); DotColor = TldmColors::Cyan(); break;
			case ETldmTracking::Limited:      Label = TEXT("Tracking limited"); break;
			case ETldmTracking::Unsupported:  Label = TEXT("AR unavailable"); DotColor = TldmColors::Danger(); break;
			}
			if (AR && AR->IsDesktopMode())
			{
				Label += TEXT(" (preview)");
			}
		}
		BadgeText->SetText(FText::FromString(Label));
		BadgeDot->SetBrushColor(DotColor);

		if (Tracking == ETldmTracking::Unsupported)
		{
			CoachTitle->SetText(FText::FromString(TEXT("AR is not available")));
			CoachBody->SetText(FText::FromString(TEXT("This phone could not start ARCore. Turn the camera off to use the virtual scene.")));
		}
		else if (Tracking == ETldmTracking::Limited)
		{
			CoachTitle->SetText(FText::FromString(TEXT("Tracking limited")));
			CoachBody->SetText(FText::FromString(TEXT("Move more slowly and point at a surface with more texture and light.")));
		}
		else
		{
			CoachTitle->SetText(FText::FromString(TEXT("Scan the surface")));
			CoachBody->SetText(FText::FromString(TEXT("Move your phone slowly over a well lit table or floor until the ring turns cyan.")));
		}
	}

	// ---- Coaching overlay --------------------------------------------------------------
	const bool bShowCoach = bCameraOn && !Exhibit && Tracking != ETldmTracking::Locked;
	if (bShowCoach != bCoachVisible)
	{
		bCoachVisible = bShowCoach;
		ShowPanel(CoachPanel, bShowCoach, ESlateVisibility::HitTestInvisible);
	}
	if (bShowCoach)
	{
		static const TCHAR* Frames[] = { TEXT("O   o   o"), TEXT("o   O   o"), TEXT("o   o   O") };
		CoachDots->SetText(FText::FromString(Frames[static_cast<int32>(Time * 3.f) % 3]));
	}

	// ---- Drift prompt ------------------------------------------------------------------
	if (DriftCard)
	{
		ShowPanel(DriftCard, PC->IsDriftPromptVisible(), ESlateVisibility::Visible);
	}

	// ---- Contextual hint -------------------------------------------------------------
	FString Hint;
	if (!PC->GetActiveToast(Hint))
	{
		if (!Exhibit)
		{
			if (bCameraOn && Tracking == ETldmTracking::Locked && Selected)
			{
				Hint = FString::Printf(TEXT("Tap to place the %s"), *Selected->GetShortName());
			}
		}
		else if (Mode == ETldmARMode::Explore && PC->GetSelectedHotspot() == INDEX_NONE)
		{
			Hint = TEXT("Drag to turn  \u00B7  Pinch to resize  \u00B7  Tap a pin to read");
		}
		else if (Mode == ETldmARMode::Discover && PC->GetDiscoverStage() == ETldmDiscoverStage::Finding)
		{
			Hint = TEXT("Drag to turn the model  \u00B7  Tap the part from memory");
		}
		if (bShowCoach)
		{
			Hint.Reset();
		}
	}
	if (Hint != LastHint)
	{
		LastHint = Hint;
		if (!Hint.IsEmpty()) { HintText->SetText(FText::FromString(Hint)); }
		ShowPanel(HintBox, !Hint.IsEmpty(), ESlateVisibility::HitTestInvisible);
	}
}

void UTldmARScreen::UpdateActionButtons()
{
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC ? PC->GetPlacedExhibit() : nullptr;
	if (!Exhibit)
	{
		return;
	}
	for (int32 i = 0; i < ActionButtons.Num(); ++i)
	{
		const bool bActive = Exhibit->IsActionActive(ActionTypes[i]);
		const FLinearColor Foreground = bActive ? TldmColors::OnAccent() : TldmColors::White();
		FTldmGlassPiece* Glass = FindGlass(ActionGlass[i]);
		if (Glass)
		{
			Glass->Tint = bActive ? CyanGlass() : NoTint();
		}
		ActionButtons[i]->SetBackgroundColor(bActive && !Glass ? TldmColors::Cyan() : TldmColors::Clear());
		ActionLabels[i]->SetText(FText::FromString(Exhibit->GetActionLabel(ActionTypes[i], bActive)));
		ActionLabels[i]->SetColorAndOpacity(FSlateColor(Foreground));
		if (ActionIcons.IsValidIndex(i) && ActionIcons[i])
		{
			ActionIcons[i]->SetColorAndOpacity(Foreground);
		}
	}
}

void UTldmARScreen::UpdateSimulation(float DeltaTime)
{
	ATldmPlayerController* PC = GetAppController();
	if (!PC || PC->GetMode() != ETldmARMode::Operate)
	{
		return;
	}
	const ATldmExhibitActor* Exhibit = PC->GetPlacedExhibit();

	if (!bHelmHeld)
	{
		HelmAngle = FMath::FInterpTo(HelmAngle, 0.f, DeltaTime, 4.f);
	}
	if (HelmWheel)
	{
		HelmWheel->SetRenderTransformAngle(HelmAngle);
	}
	if (RudderText)
	{
		const int32 Degrees = FMath::RoundToInt(FMath::Abs(HelmAngle) / MaxHelmAngle * 35.f); // Real rudders max out near 35 degrees.
		const FString Label = Degrees == 0 ? FString(TEXT("Midships"))
			: FString::Printf(TEXT("%s %d deg"), HelmAngle > 0.f ? TEXT("Starboard") : TEXT("Port"), Degrees);
		RudderText->SetText(FText::FromString(Label));
	}

	PC->SetSimInput(ThrottleValue, HelmAngle / MaxHelmAngle);

	if (SimStats && Exhibit)
	{
		SimStats->SetText(FText::FromString(FString::Printf(TEXT("%d FPS   %.0f kn   HDG %03d"),
			FMath::RoundToInt(PC->GetSmoothedFPS()), Exhibit->GetSpeedKnots(), FMath::RoundToInt(Exhibit->GetHeadingDegrees()) % 360)));
	}
}

// ---------------------------------------------------------------------------
// Game panels (CR-01)
// ---------------------------------------------------------------------------

UWidget* UTldmARScreen::MakeHudButton(const FString& Label, const FLinearColor& Tint, const FLinearColor& Foreground, TFunction<void()> OnClick)
{
	UButton* Button = MakeTextButton(Label, 21, TldmColors::Clear(), Foreground, FMargin(26.f, 14.f), 999.f, MoveTemp(OnClick));
	return MakeLiquid(MakeLiquidGlass(Button, 999.f, FMargin(0.f), ETldmGlassKind::Inset, true, Tint), Button);
}

UWidget* UTldmARScreen::MakeCheckRow(const FString& Label, bool bDone)
{
	UHorizontalBox* Row = MakeHBox();
	UWidget* Mark = nullptr;
	if (bDone)
	{
		Mark = MakeIconBadge(TEXT("check"), 22.f, 34.f, 17.f, TldmColors::Cyan(), TldmColors::OnAccent());
	}
	if (!Mark)
	{
		// Empty ring for a step still to do (also the fallback if the check icon is missing).
		Mark = MakeOutlineBox(TldmColors::Clear(), bDone ? TldmColors::Cyan() : TldmColors::White(0.6f), 17.f, FMargin(0.f));
	}
	AddH(Row, MakeSizeBox(Mark, 34.f, 34.f));
	AddH(Row, MakeText(Label, 21, bDone ? TldmColors::White(0.65f) : TldmColors::White(), !bDone, false), FMargin(12.f, 0.f, 0.f, 0.f));
	return Row;
}

void UTldmARScreen::BuildLevelPanel(UCanvasPanel* Canvas)
{
	LevelBody = MakeVBox();
	UWidget* Panel = MakeLiquidGlass(LevelBody, 26.f, FMargin(24.f, 18.f), ETldmGlassKind::Panel, true);
	Panel->SetVisibility(ESlateVisibility::Collapsed); // shown by RefreshLevelPanel
	LevelPanel = Panel;
	AddToCanvas(Canvas, Panel, FAnchors(0.f, 0.f), FMargin(24.f, PanelTop, 0.f, 0.f), FVector2D(0.f, 0.f), true);
}

void UTldmARScreen::RefreshLevelPanel()
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	if (!PC || !Exhibit || !Progress || !LevelPanel || !LevelBody)
	{
		return;
	}
	const ETldmARMode Mode = PC->GetMode();
	const ETldmDiscoverStage Stage = PC->GetDiscoverStage();
	const bool bExploreDone = Progress->IsExploreDone(Exhibit->Id);
	const int32 Read = Progress->GetReadCount(Exhibit->Id);
	const int32 Total = Exhibit->Hotspots.Num();
	// Level 1 keeps the panel up; Level 2 hides it while the question card is open.
	const bool bShow = PC->HasPlacedExhibit() && (Mode == ETldmARMode::Explore
		|| (Mode == ETldmARMode::Discover && Stage != ETldmDiscoverStage::Answering));

	const FString Key = FString::Printf(TEXT("%d|%d|%d%d%d|%d|%d|%d|%d|%d|%d|%s"), static_cast<int32>(Mode), bShow ? 1 : 0,
		PC->HasPlacedOnce() ? 1 : 0, PC->HasScaledOnce() ? 1 : 0, PC->HasRotatedOnce() ? 1 : 0, bExploreDone ? 1 : 0, Read,
		static_cast<int32>(Stage), PC->GetDiscoverStep(), PC->GetDiscoverMisses(), PC->GetRoundPoints(), *PC->GetDiscoverTip());
	if (Key == LevelPanelKey)
	{
		return;
	}
	LevelPanelKey = Key;
	LevelBody->ClearChildren();
	ShowPanel(LevelPanel, bShow, ESlateVisibility::SelfHitTestInvisible);
	if (!bShow)
	{
		return;
	}

	if (Mode == ETldmARMode::Explore)
	{
		AddV(LevelBody, MakeText(TEXT("LEVEL 1  ·  EXPLORE"), 16, TldmColors::BrassOnGlass(), true, false));
		if (bExploreDone)
		{
			// Done: a short panel, so it covers as little of the model as possible.
			AddV(LevelBody, MakeText(FString::Printf(TEXT("Level 1 complete  \u00B7  %d / %d read"), FMath::Min(Read, Total), Total), 20, TldmColors::Cyan(), true, false),
				FMargin(0.f, 8.f, 0.f, 10.f));
			AddV(LevelBody, MakeHudButton(TEXT("Test yourself in Discover"), BrassUnderWords(), TldmColors::White(),
				[PC]() { PC->SetMode(ETldmARMode::Discover); }), FMargin(0.f), HAlign_Left);
			return;
		}
		AddV(LevelBody, MakeCheckRow(TEXT("Place the model"), PC->HasPlacedOnce() || bExploreDone), FMargin(0.f, 12.f, 0.f, 0.f));
		AddV(LevelBody, MakeCheckRow(TEXT("Pinch to resize"), PC->HasScaledOnce() || bExploreDone), FMargin(0.f, 10.f, 0.f, 0.f));
		AddV(LevelBody, MakeCheckRow(TEXT("Drag or twist to rotate"), PC->HasRotatedOnce() || bExploreDone), FMargin(0.f, 10.f, 0.f, 0.f));
		AddV(LevelBody, MakeCheckRow(FString::Printf(TEXT("Read the hotspots  %d / %d"), FMath::Min(Read, Total), Total), Read >= Total),
			FMargin(0.f, 10.f, 0.f, 0.f));
		return;
	}

	// Discover
	AddV(LevelBody, MakeText(TEXT("LEVEL 2  ·  DISCOVER"), 16, TldmColors::BrassOnGlass(), true, false));
	if (Stage == ETldmDiscoverStage::Finished)
	{
		const int32 Count = PC->GetDiscoverCount();
		AddV(LevelBody, MakeText(TEXT("Round complete"), 26, TldmColors::Cyan(), true, false), FMargin(0.f, 8.f, 0.f, 6.f));
		AddV(LevelBody, MakeText(FString::Printf(TEXT("Found on the first try  %d / %d"), PC->GetRoundFound(), Count), 20, TldmColors::White(), false, false));
		AddV(LevelBody, MakeText(FString::Printf(TEXT("Correct answers  %d / %d"), PC->GetRoundCorrect(), Count), 20, TldmColors::White(), false, false),
			FMargin(0.f, 4.f, 0.f, 0.f));
		AddV(LevelBody, MakeText(FString::Printf(TEXT("New points this round  +%d"), PC->GetRoundPoints()), 20, TldmColors::White(0.85f), false, false),
			FMargin(0.f, 4.f, 0.f, 14.f));
		AddV(LevelBody, MakeHudButton(TEXT("Play again"), BrassUnderWords(), TldmColors::White(), [PC]() { PC->StartDiscoverRound(); }),
			FMargin(0.f), HAlign_Left);
		return;
	}
	const int32 Target = PC->GetDiscoverTarget();
	if (!Exhibit->Hotspots.IsValidIndex(Target))
	{
		AddV(LevelBody, MakeHudButton(TEXT("Start"), BrassUnderWords(), TldmColors::White(), [PC]() { PC->StartDiscoverRound(); }),
			FMargin(0.f, 10.f, 0.f, 0.f), HAlign_Left);
		return;
	}
	AddV(LevelBody, MakeText(FString::Printf(TEXT("Part %d of %d"), PC->GetDiscoverStep() + 1, PC->GetDiscoverCount()), 18, TldmColors::White(0.75f), true, false),
		FMargin(0.f, 6.f, 0.f, 0.f));
	AddV(LevelBody, MakeSizeBox(MakeText(FString::Printf(TEXT("Tap the %s"), *Exhibit->Hotspots[Target].Title), 26, TldmColors::White(), true), 460.f, 0.f),
		FMargin(0.f, 4.f, 0.f, 0.f));
	if (!PC->GetDiscoverTip().IsEmpty())
	{
		AddV(LevelBody, MakeSizeBox(MakeText(PC->GetDiscoverTip(), 19, TldmColors::Amber(), false), 460.f, 0.f), FMargin(0.f, 8.f, 0.f, 0.f));
	}
	else
	{
		AddV(LevelBody, MakeText(FString::Printf(TEXT("First try earns %d points"), FMath::Max(0, Exhibit->Hotspots[Target].Quiz.FindPoints)),
			18, TldmColors::Cyan(), false, false), FMargin(0.f, 8.f, 0.f, 0.f));
	}
	AddV(LevelBody, MakeHudButton(TEXT("Skip"), NoTint(), TldmColors::White(), [PC]() { PC->NextDiscoverTarget(); }),
		FMargin(0.f, 12.f, 0.f, 0.f), HAlign_Left);
}

void UTldmARScreen::RefreshPoints()
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	if (!Progress || !PointsText || Progress->GetRevision() == LastPointsRevision)
	{
		return;
	}
	LastPointsRevision = Progress->GetRevision();
	// Each vehicle has its own points pool, so the chip shows the points of the vehicle on screen.
	const FTldmExhibit* Exhibit = PC->GetSelectedExhibit();
	PointsText->SetText(FText::FromString(FString::Printf(TEXT("%d pts"), Exhibit ? Progress->GetExhibitPoints(Exhibit->Id) : 0)));
	LevelPanelKey.Reset(); // counts on the level panel may have changed too
	MissionPanelKey.Reset();
}

void UTldmARScreen::StepHotspot(int32 Direction)
{
	ATldmPlayerController* PC = GetAppController();
	const ATldmExhibitActor* Exhibit = PC ? PC->GetPlacedExhibit() : nullptr;
	if (!Exhibit)
	{
		return;
	}
	const int32 Count = Exhibit->GetHotspotCount();
	int32 Index = PC->GetSelectedHotspot();
	if (Count > 0)
	{
		PC->OpenHotspot((Index + Direction + Count) % Count); // counts as read in Level 1
	}
}

void UTldmARScreen::RebuildQuizArea()
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	if (!QuizArea || !InfoBody || !InfoNav || !PC)
	{
		return;
	}
	QuizArea->ClearChildren();
	const bool bDiscover = (PC->GetMode() == ETldmARMode::Discover);
	if (!bDiscover || !Exhibit || !Exhibit->Hotspots.IsValidIndex(QuizHotspot))
	{
		// Level 1: the card is for reading. No question, and the arrows step through every hotspot.
		QuizView = EQuizView::Closed;
		InfoBody->SetVisibility(ESlateVisibility::Visible);
		InfoNav->SetVisibility(ESlateVisibility::Visible);
		return;
	}

	// Level 2: no stepping. The text stays hidden until the question is answered, since it gives the answer away.
	InfoNav->SetVisibility(ESlateVisibility::Collapsed);
	InfoBody->SetVisibility(QuizView == EQuizView::Answered ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	const FTldmQuiz& Quiz = Exhibit->Hotspots[QuizHotspot].Quiz;
	auto AddContinue = [this, PC]()
	{
		AddV(QuizArea, MakeHudButton(TEXT("Continue"), BrassUnderWords(), TldmColors::White(),
			[PC]() { PC->NextDiscoverTarget(); }), FMargin(0.f, 14.f, 0.f, 0.f), HAlign_Left);
	};

	if (QuizView != EQuizView::Answered)
	{
		// How the part was found, then its question.
		const int32 FindAward = PC->GetLastFindAward();
		const FString Found = PC->WasLastFindCorrect()
			? (FindAward > 0 ? FString::Printf(TEXT("Found it on the first try!  +%d points"), FindAward)
				: FString(TEXT("Found it on the first try!")))
			: FString(TEXT("Found it. Next time, try to get it on the first tap."));
		AddV(QuizArea, MakeText(Found, 20, TldmColors::Cyan(), true));
		if (!Quiz.IsValid())
		{
			AddContinue();
			return;
		}
		QuizView = EQuizView::Asking;
		AddV(QuizArea, MakeText(TEXT("QUESTION"), 16, TldmColors::BrassOnGlass(), true, false), FMargin(0.f, 14.f, 0.f, 0.f));
		AddV(QuizArea, MakeText(Quiz.Question, 24, TldmColors::White(), true), FMargin(0.f, 6.f, 0.f, 14.f));
		for (int32 i = 0; i < Quiz.Choices.Num(); ++i)
		{
			AddV(QuizArea, MakeHudButton(Quiz.Choices[i], NoTint(), TldmColors::White(),
				[this, PC, i]()
				{
					QuizChoice = i;
					const FTldmPointsResult Result = PC->AnswerQuiz(QuizHotspot, i, bQuizCorrect);
					QuizAward = Result.PointsAwarded;
					QuizView = EQuizView::Answered;
					RebuildQuizArea();
				}), FMargin(0.f, 0.f, 0.f, 10.f));
		}
		return;
	}

	FString Message;
	if (bQuizCorrect)
	{
		Message = QuizAward > 0 ? FString::Printf(TEXT("Correct!  +%d points"), QuizAward)
			: FString(TEXT("Correct! You already earned the points for this one."));
	}
	else
	{
		// A wrong answer still teaches the fact, and the text below explains it.
		Message = FString::Printf(TEXT("Not quite. The answer is: %s"), *Quiz.Choices[Quiz.Answer]);
	}
	AddV(QuizArea, MakeText(Message, 23, bQuizCorrect ? TldmColors::Cyan() : TldmColors::Amber(), true));
	AddContinue();
}

void UTldmARScreen::BuildMissionPanel(UCanvasPanel* Canvas)
{
	MissionBody = MakeVBox();
	UWidget* Card = MakeLiquidGlass(MissionBody, 26.f, FMargin(24.f, 18.f), ETldmGlassKind::Panel, true);
	Card->SetVisibility(ESlateVisibility::Collapsed); // shown in Command by UpdateVisibility
	MissionCard = Card;
	// Inside the Operate layer, so it hides with the rest of the Command controls.
	AddToCanvas(OperateLayer ? OperateLayer.Get() : Canvas, Card, FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(24.f, PanelTop, 24.f, 0.f), FVector2D(0.f, 0.f), true);
}

void UTldmARScreen::RefreshMissionPanel()
{
	ATldmPlayerController* PC = GetAppController();
	const FTldmExhibit* Exhibit = PC ? PC->GetSelectedExhibit() : nullptr;
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	if (!PC || !Exhibit || !Progress || !MissionBody || PC->GetMode() != ETldmARMode::Operate || !Exhibit->Mission.IsValid())
	{
		return;
	}
	const FTldmMissionRun& Run = PC->GetMissionRun();
	const FString Key = FString::Printf(TEXT("%d|%d|%d|%d"), static_cast<int32>(Run.GetState()), Run.GetStepIndex(), bMissionCardHidden ? 1 : 0,
		Progress->GetBestMissionScore(Exhibit->Id));
	if (Key == MissionPanelKey)
	{
		return;
	}
	MissionPanelKey = Key;
	MissionBody->ClearChildren();
	MissionTimerText = nullptr;
	MissionStepText = nullptr;

	const FTldmMission& Mission = Exhibit->Mission;
	const int32 Best = Progress->GetBestMissionScore(Exhibit->Id);

	switch (Run.GetState())
	{
	case ETldmMissionState::Idle:
	{
		if (bMissionCardHidden)
		{
			// Free driving: a small pill brings the mission back.
			AddV(MissionBody, MakeHudButton(FString::Printf(TEXT("Mission: %s"), *Mission.Title), BrassUnderWords(), TldmColors::White(),
				[this]() { bMissionCardHidden = false; MissionPanelKey.Reset(); }), FMargin(0.f), HAlign_Left);
			break;
		}
		AddV(MissionBody, MakeText(TEXT("LEVEL 3  ·  MISSION"), 16, TldmColors::BrassOnGlass(), true, false));
		AddV(MissionBody, MakeText(Mission.Title, 27, TldmColors::White(), true, false), FMargin(0.f, 4.f, 0.f, 6.f));
		AddV(MissionBody, MakeText(Mission.Goal, 20, TldmColors::White(0.85f)));
		const FString Facts = FString::Printf(TEXT("Time limit %s  ·  Up to %d points  ·  %s"), *FormatClock(Mission.TimeLimit), Mission.GetMaxScore(),
			Best > 0 ? *FString::Printf(TEXT("Best %d"), Best) : TEXT("Not completed yet"));
		AddV(MissionBody, MakeText(Facts, 18, TldmColors::Cyan(), true), FMargin(0.f, 10.f, 0.f, 14.f));
		UHorizontalBox* Buttons = MakeHBox();
		AddH(Buttons, MakeHudButton(TEXT("Start mission"), BrassUnderWords(), TldmColors::White(), [PC]() { PC->StartMission(); }));
		AddH(Buttons, MakeHudButton(TEXT("Free drive"), NoTint(), TldmColors::White(),
			[this]() { bMissionCardHidden = true; MissionPanelKey.Reset(); }), FMargin(12.f, 0.f, 0.f, 0.f));
		AddV(MissionBody, Buttons, FMargin(0.f), HAlign_Left);
		break;
	}
	case ETldmMissionState::Running:
	{
		UHorizontalBox* Row = MakeHBox();
		MissionStepText = MakeText(TEXT(""), 21, TldmColors::White(), true);
		MissionTimerText = MakeText(TEXT(""), 30, TldmColors::Cyan(), true, false, ETextJustify::Right);
		UVerticalBox* Left = MakeVBox();
		AddV(Left, MakeText(FString::Printf(TEXT("%s  ·  STEP %d OF %d"), *Mission.Title.ToUpper(), Run.GetStepIndex() + 1, Run.GetStepCount()),
			16, TldmColors::BrassOnGlass(), true, false));
		AddV(Left, MissionStepText, FMargin(0.f, 4.f, 0.f, 0.f));
		AddH(Row, Left, FMargin(0.f), true);
		AddH(Row, MissionTimerText, FMargin(16.f, 0.f));
		AddH(Row, MakeHudButton(TEXT("Stop"), NoTint(), TldmColors::White(), [PC]() { PC->StopMission(); }));
		AddV(MissionBody, Row);
		break;
	}
	case ETldmMissionState::Succeeded:
	case ETldmMissionState::Failed:
	{
		const bool bWon = Run.GetState() == ETldmMissionState::Succeeded;
		AddV(MissionBody, MakeText(bWon ? TEXT("Mission complete") : TEXT("Time is up"), 28, bWon ? TldmColors::Cyan() : TldmColors::Amber(), true, false));
		FString Detail;
		if (bWon)
		{
			const int32 Award = PC->GetLastMissionAward();
			Detail = Award > 0 ? FString::Printf(TEXT("Score %d. New best: +%d points."), Run.GetScore(), Award)
				: FString::Printf(TEXT("Score %d. Your best stays at %d. Finish faster to beat it."), Run.GetScore(), Best);
		}
		else
		{
			Detail = FString::Printf(TEXT("You reached %d of %d steps. Try again: every attempt starts from the same place."), Run.GetStepIndex(), Run.GetStepCount());
		}
		AddV(MissionBody, MakeText(Detail, 20, TldmColors::White(0.9f)), FMargin(0.f, 6.f, 0.f, 14.f));
		UHorizontalBox* Buttons = MakeHBox();
		AddH(Buttons, MakeHudButton(TEXT("Try again"), BrassUnderWords(), TldmColors::White(), [PC]() { PC->StartMission(); }));
		AddH(Buttons, MakeHudButton(TEXT("Close"), NoTint(), TldmColors::White(), [PC]() { PC->StopMission(); }),
			FMargin(12.f, 0.f, 0.f, 0.f));
		AddV(MissionBody, Buttons, FMargin(0.f), HAlign_Left);
		break;
	}
	}
}

void UTldmARScreen::UpdateMissionHud()
{
	ATldmPlayerController* PC = GetAppController();
	if (!PC || !PC->GetMissionRun().IsRunning() || !MissionTimerText || !MissionStepText)
	{
		return;
	}
	const FTldmMissionRun& Run = PC->GetMissionRun();
	const float Left = Run.GetTimeLeft();
	MissionTimerText->SetText(FText::FromString(FormatClock(Left)));
	// The last ten seconds turn amber, so the visitor feels the pressure without reading numbers.
	MissionTimerText->SetColorAndOpacity(FSlateColor(Left <= 10.f ? TldmColors::Amber() : TldmColors::Cyan()));
	FString Step = Run.GetStepLabel();
	if (Run.GetHoldProgress() > 0.f)
	{
		Step += FString::Printf(TEXT("  (%d%%)"), FMath::RoundToInt(Run.GetHoldProgress() * 100.f));
	}
	MissionStepText->SetText(FText::FromString(Step));
}
