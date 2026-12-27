#include "UI/TldmNavBar.h"
#include "UI/TldmBackdropCapture.h"
#include "AR/TldmColors.h"
#include "Core/TldmPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/SafeZone.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/OverlaySlot.h"
#include "Components/VerticalBox.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr int32 TabCount = 3;
	constexpr float SideMargin = 28.f;
	constexpr float BottomMargin = 20.f;
	constexpr float PillInsetX = 8.f;
	constexpr float PillInsetY = 10.f;
	constexpr float HideDistance = 280.f;     // far enough to clear the gesture bar
	constexpr float DragThreshold = 14.f;     // finger travel before a press becomes a drag

	// The bar slides in and out without a rebound.
	constexpr float BarStiffness = 300.f;
	constexpr float BarDamping = 34.f;
	// The body lifts and leans with one small bounce: response 0.36 s, damping ratio 0.6.
	constexpr float BodyStiffness = 305.f;
	constexpr float BodyDamping = 21.f;
	constexpr float BodyLift = 1.025f;
	constexpr float MaxLeanX = 10.f;
	constexpr float MaxLeanY = 14.f;

	constexpr float UnitsPerPoint = UTldmNavBar::BarHeight / 62.f; // the design guide's bar is 62 points high
	constexpr float GlassMargin = 60.f;       // room around the bar for the shadow and the lifted lens
	constexpr float LensGrowX = 22.f;         // the lens outgrows the pill by this much on each side
	constexpr float LensGrowY = 18.f;
	constexpr float LensMinSeconds = 0.22f;   // a quick tap still shows the lens
	constexpr float LensArrived = 8.f;        // the lens lowers only once it is this near its tab
	constexpr float TestHoldSeconds = 3.f;

	const TCHAR* const GlassMaterialPath = TEXT("/Game/UI/Materials/M_TldmGlass.M_TldmGlass");

	/** Test aid: 0 bent glass, 1 bent glass with timings, 2 frosted with timings. Survives a theme change. */
	int32 TestMode = 0;

	/** Soft limit: follows the finger at first, then resists and never passes Limit. */
	float RubberBand(float Pull, float Limit)
	{
		return Limit * Pull / (FMath::Abs(Pull) + Limit);
	}

	struct FTabInfo { const TCHAR* Icon; const TCHAR* Label; ETldmScreen Screen; };
	const FTabInfo Tabs[TabCount] = {
		{ TEXT("home"), TEXT("Home"), ETldmScreen::Home },
		{ TEXT("collection"), TEXT("Collection"), ETldmScreen::Collection },
		{ TEXT("info"), TEXT("About"), ETldmScreen::About },
	};
}

int32 UTldmNavBar::TabIndexOf(ETldmScreen Screen)
{
	for (int32 i = 0; i < TabCount; ++i)
	{
		if (Tabs[i].Screen == Screen)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void UTldmNavBar::BuildUI(UCanvasPanel* Root)
{
	// Only the bar itself takes touches; everything else lets them through to the page below.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass());
	Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToCanvas(Root, Safe, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	UOverlay* Area = MakeOverlay();
	Area->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Safe->AddChild(Area);

	// Copies the page behind the bar, before the bar itself is drawn.
	Capture = WidgetTree->ConstructWidget<UTldmBackdropCapture>(UTldmBackdropCapture::StaticClass());
	AddToOverlay(Area, MakeSizeBox(Capture, 0.f, BarHeight + BottomMargin + GlassMargin), HAlign_Fill, VAlign_Bottom);

	// Look A: bent glass. One image draws the shadow, the bar and the lens.
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, GlassMaterialPath))
	{
		GlassMaterial = UMaterialInstanceDynamic::Create(Material, this);
		GlassImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		GlassImage->SetBrushFromMaterial(GlassMaterial);
		GlassImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	// Look B: the frosted panel with a plain pill.
	UCanvasPanel* PillCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	PillCanvas->SetVisibility(ESlateVisibility::HitTestInvisible);
	FrostedPill = MakeBox(TldmColors::GlassPill(), 999.f, FMargin(0.f));
	FrostedPillSlot = AddToCanvas(PillCanvas, FrostedPill, FAnchors(0.5f, 0.5f), FMargin(0.f, 0.f, 100.f, BarHeight - 2.f * PillInsetY), FVector2D(0.5f, 0.5f));
	Frosted = MakeGlass(PillCanvas, 999.f, FMargin(0.f));

	// Icons and labels (drawn, not touched).
	UHorizontalBox* Row = MakeHBox();
	Row->SetVisibility(ESlateVisibility::HitTestInvisible);
	for (const FTabInfo& Tab : Tabs)
	{
		UVerticalBox* Item = MakeVBox();
		UImage* Icon = MakeIcon(Tab.Icon, 46.f, FLinearColor::White); // RefreshTabColors multiplies its colour onto this
		UTextBlock* Label = MakeText(Tab.Label, 21, TldmColors::Muted(), true, false, ETextJustify::Center);
		if (Icon)
		{
			AddV(Item, Icon, FMargin(0.f), HAlign_Center);
		}
		AddV(Item, Label, FMargin(0.f, 6.f, 0.f, 0.f), HAlign_Center);
		AddH(Row, Item, FMargin(0.f), true, VAlign_Center);
		TabIcons.Add(Icon);
		TabLabels.Add(Label);
	}

	// One touch surface for the whole bar, so a drag can cross tabs.
	UTldmTouchPad* Pad = MakeTouchPad();
	Pad->OnPad = [this](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size) { HandlePad(Event, Local, Size); };

	UOverlay* BodyLayers = MakeOverlay();
	BodyLayers->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddToOverlay(BodyLayers, Frosted, HAlign_Fill, VAlign_Fill);
	if (GlassImage)
	{
		AddToOverlay(BodyLayers, GlassImage, HAlign_Fill, VAlign_Fill, FMargin(-GlassMargin));
	}
	AddToOverlay(BodyLayers, Row, HAlign_Fill, VAlign_Fill);
	Body = BodyLayers;

	// The pad sits outside the body, so the body's lean does not shift the touch positions.
	UOverlay* Inner = MakeOverlay();
	AddToOverlay(Inner, BodyLayers, HAlign_Fill, VAlign_Fill);
	AddToOverlay(Inner, Pad, HAlign_Fill, VAlign_Fill);

	USizeBox* Sized = MakeSizeBox(Inner, 0.f, BarHeight);
	Bar = Sized;
	AddToOverlay(Area, Sized, HAlign_Fill, VAlign_Bottom, FMargin(SideMargin, 0.f, SideMargin, BottomMargin));

	// Start hidden below the screen; the controller reveals it on the first tab page.
	SetSpringFeel(Bar, BarStiffness, BarDamping);
	SetSpringFeel(Body, BodyStiffness, BodyDamping);
	SnapSpring(Bar, FVector2D(1.f, 1.f), FVector2D(0.f, HideDistance));
	Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
	RefreshTabColors();
	ApplyMode();
}

// ---------------------------------------------------------------------------
// Look
// ---------------------------------------------------------------------------

void UTldmNavBar::ApplyMode()
{
	static const IConsoleVariable* CopyVar = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.CopyBackbufferToSlatePostRenderTargets"));
	const bool bCanBend = GlassImage && CopyVar && CopyVar->GetInt() > 0 && FPlatformMisc::SupportsBackbufferSampling();
	const bool bBend = bCanBend && TestMode != 2;
	UE_LOG(LogTemp, Display, TEXT("TLDM glass bar: %s (material %d, copy %d, sampling %d)"), bBend ? TEXT("bent") : TEXT("frosted"),
		GlassImage ? 1 : 0, CopyVar ? CopyVar->GetInt() : -1, FPlatformMisc::SupportsBackbufferSampling() ? 1 : 0);

	if (GlassImage)
	{
		GlassImage->SetVisibility(bBend ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	Frosted->SetVisibility(bBend ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	// No copy while the bar is away, so the AR page pays nothing for it.
	Capture->SetVisibility(bBend && bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UTldmNavBar::StepTestMode()
{
#if !UE_BUILD_SHIPPING
	const bool bHadStats = TestMode != 0;
	TestMode = (TestMode + 1) % 3;
	const bool bWantsStats = TestMode != 0;
	if (bHadStats != bWantsStats)
	{
		if (ATldmPlayerController* PC = GetAppController())
		{
			PC->ConsoleCommand(TEXT("stat unit"));
		}
	}
	ApplyMode();
#endif
}

void UTldmNavBar::RefreshTabColors()
{
	// Glass sits over anything, so unselected tabs use the body text colour, not the pale secondary one.
	for (int32 i = 0; i < TabCount; ++i)
	{
		const FLinearColor Color = (i == ActiveIndex) ? TldmColors::Heading() : TldmColors::Ink();
		if (TabIcons.IsValidIndex(i) && TabIcons[i]) { TabIcons[i]->SetColorAndOpacity(Color); }
		if (TabLabels.IsValidIndex(i) && TabLabels[i]) { TabLabels[i]->SetColorAndOpacity(FSlateColor(Color)); }
	}
}

void UTldmNavBar::PushToMaterial()
{
	if (!GlassMaterial || !GlassImage || !GlassImage->IsVisible())
	{
		return;
	}
	const FGeometry& Geometry = GlassImage->GetCachedGeometry();
	const FVector2D Quad(Geometry.GetLocalSize());
	if (Quad.X <= 0.f)
	{
		return;
	}
	const float Lift = FMath::Clamp(LensLift.Value, 0.f, 1.f);
	const float Squash = LensSquash.Value;
	const float HalfX = (BarWidth / TabCount * 0.5f - PillInsetX + LensGrowX * Lift) * (1.f + Squash);
	const float HalfY = (BarHeight * 0.5f - PillInsetY + LensGrowY * Lift) * (1.f - Squash * 0.7f);
	const bool bDark = TldmColors::IsDark();

	GlassMaterial->SetVectorParameterValue(TEXT("Quad"), FLinearColor(Quad.X, Quad.Y,
		Geometry.GetAccumulatedLayoutTransform().GetScale(), bDark ? 1.f : 0.f));
	GlassMaterial->SetVectorParameterValue(TEXT("Bar"), FLinearColor(BarWidth * 0.5f, BarHeight * 0.5f, UnitsPerPoint, bDark ? 0.16f : 0.12f));
	GlassMaterial->SetVectorParameterValue(TEXT("Lens"), FLinearColor(LensX.Value, 0.f, HalfX, HalfY));
	GlassMaterial->SetVectorParameterValue(TEXT("State"), FLinearColor(Lift, Glow.Value, Touch.X, Touch.Y));
}

// ---------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------

void FTldmGlassSpring::Step(float Response, float DampingRatio, float DeltaTime)
{
	const float Omega = 2.f * PI / Response;
	const float MaxStep = 1.f / 120.f;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaTime / MaxStep), 1, 12);
	const float Dt = FMath::Min(DeltaTime, MaxStep * 12.f) / Steps;
	for (int32 i = 0; i < Steps; ++i)
	{
		Velocity += (Omega * Omega * (Target - Value) - 2.f * DampingRatio * Omega * Velocity) * Dt;
		Value += Velocity * Dt;
	}
}

float UTldmNavBar::TabCentre(int32 Index) const
{
	return BarWidth * ((Index + 0.5f) / TabCount - 0.5f);
}

void UTldmNavBar::SelectTab(int32 Index)
{
	ActiveIndex = FMath::Clamp(Index, 0, TabCount - 1);
	LensX.Target = TabCentre(ActiveIndex);
	RefreshTabColors();
}

void UTldmNavBar::SetActiveScreen(ETldmScreen Screen)
{
	const int32 Index = TabIndexOf(Screen);
	if (Index == INDEX_NONE)
	{
		if (bShown)
		{
			bShown = false;
			SetSpringTarget(Bar, FVector2D(1.f, 1.f), FVector2D(0.f, HideDistance));
			Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		return;
	}
	if (!bShown)
	{
		bShown = true;
		SetSpringTarget(Bar, FVector2D(1.f, 1.f), FVector2D::ZeroVector);
		Bar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		ApplyMode();
	}
	if (Index != ActiveIndex)
	{
		SelectTab(Index);
	}
}

void UTldmNavBar::LeanToward(const FVector2D& Local, const FVector2D& Size)
{
	// The bar follows the finger a little inside its edges and further outside them, and gets longer
	// along the pull and thinner across it, as a drop would.
	auto Pull = [](float At, float Length)
	{
		const float FromMiddle = At - Length * 0.5f;
		const float Outside = FMath::Max(FMath::Abs(FromMiddle) - Length * 0.5f, 0.f);
		return FMath::Sign(FromMiddle) * (Outside * 0.25f + (FMath::Abs(FromMiddle) - Outside) * 0.012f);
	};
	const float LeanX = RubberBand(Pull(Local.X, Size.X), MaxLeanX);
	const float LeanY = RubberBand(Pull(Local.Y, Size.Y), MaxLeanY);
	const float StretchY = FMath::Abs(LeanY) / MaxLeanY * 0.05f;
	const float StretchX = FMath::Abs(LeanX) / MaxLeanX * 0.012f;
	SetSpringTarget(Body, FVector2D(BodyLift + StretchX - StretchY * 0.3f, BodyLift + StretchY - StretchX), FVector2D(LeanX, LeanY));
}

void UTldmNavBar::SettleBody()
{
	SetSpringTarget(Body, FVector2D(1.f, 1.f), FVector2D::ZeroVector);
}

void UTldmNavBar::HandlePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
{
	const float X = static_cast<float>(Local.X);
	const int32 Under = FMath::Clamp(FMath::FloorToInt(X / FMath::Max(static_cast<float>(Size.X), 1.f) * TabCount), 0, TabCount - 1);
	Touch = Local - Size * 0.5f;
	switch (Event)
	{
	case ETldmPadEvent::Pressed:
		bPressed = true;
		bDragging = false;
		bTestStepped = false;
		HeldStill = 0.f;
		PressX = X;
		SinceLift = 0.f;
		LensLift.Target = 1.f;
		Glow.Target = 1.f;
		SelectTab(Under); // the lens sets off at once; the page changes when the finger lifts
		LeanToward(Local, Size);
		break;

	case ETldmPadEvent::Moved:
		if (!bDragging && FMath::Abs(X - PressX) > DragThreshold)
		{
			bDragging = true;
		}
		LeanToward(Local, Size);
		if (bDragging)
		{
			LensX.Target = FMath::Clamp(static_cast<float>(Touch.X), TabCentre(0), TabCentre(TabCount - 1));
			if (Under != ActiveIndex)
			{
				ActiveIndex = Under;
				RefreshTabColors();
			}
		}
		break;

	case ETldmPadEvent::Released:
	{
		bPressed = false;
		bDragging = false;
		Glow.Target = 0.f;
		SettleBody();
		ATldmPlayerController* PC = GetAppController();
		if (bTestStepped)
		{
			// A long hold only switched the test look, so stay on the current page.
			const int32 Current = PC ? TabIndexOf(PC->GetCurrentScreen()) : INDEX_NONE;
			SelectTab(Current == INDEX_NONE ? Under : Current);
			break;
		}
		SelectTab(Under);
		if (PC && PC->GetCurrentScreen() != Tabs[Under].Screen)
		{
			PC->ShowScreen(Tabs[Under].Screen);
		}
		break;
	}
	}
}

void UTldmNavBar::TickLens(float DeltaTime)
{
	SinceLift += DeltaTime;
	LensX.Step(bDragging ? 0.2f : 0.4f, 0.85f, DeltaTime);
	// Lower only on arrival. Lowering on the way looks like two animations.
	if (!bPressed && LensLift.Target > 0.f && SinceLift >= LensMinSeconds && FMath::Abs(LensX.Target - LensX.Value) < LensArrived)
	{
		LensLift.Target = 0.f;
	}
	LensLift.Step(0.25f, 1.f, DeltaTime);
	// Longer while it travels fast.
	LensSquash.Target = FMath::Min(FMath::Abs(LensX.Velocity) / FMath::Max(BarWidth * 6.f, 1.f), 1.f) * 0.15f;
	LensSquash.Step(0.2f, 0.7f, DeltaTime);
	Glow.Step(Glow.Target > 0.f ? 0.1f : 0.5f, 1.f, DeltaTime);

	if (FrostedPill && Frosted->IsVisible())
	{
		const float Grow = 1.f + 0.04f * LensLift.Value;
		FWidgetTransform Transform;
		Transform.Translation = FVector2D(LensX.Value, 0.f);
		Transform.Scale = FVector2D(Grow * (1.f + LensSquash.Value), Grow * (1.f - LensSquash.Value * 0.5f));
		FrostedPill->SetRenderTransform(Transform);
	}
}

void UTldmNavBar::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Tab positions follow the bar width, which is only known after layout.
	const float Width = Body ? static_cast<float>(Body->GetCachedGeometry().GetLocalSize().X) : 0.f;
	if (Width > 0.f && !FMath::IsNearlyEqual(Width, BarWidth))
	{
		BarWidth = Width;
		FrostedPillSlot->SetSize(FVector2D(BarWidth / TabCount - 2.f * PillInsetX, BarHeight - 2.f * PillInsetY));
		LensX.Target = TabCentre(ActiveIndex);
		if (!bPlaced)
		{
			bPlaced = true;
			LensX.Snap(LensX.Target);
		}
	}

	// The bar has slid away: stop copying the screen.
	if (!bShown && Capture && Capture->IsVisible() && Bar->GetRenderTransform().Translation.Y > HideDistance - 4.f)
	{
		Capture->SetVisibility(ESlateVisibility::Collapsed);
	}

	if (bPressed && !bDragging && !bTestStepped)
	{
		HeldStill += InDeltaTime;
		if (HeldStill >= TestHoldSeconds)
		{
			bTestStepped = true;
			StepTestMode();
		}
	}

	TickLens(InDeltaTime);
	PushToMaterial();
}
