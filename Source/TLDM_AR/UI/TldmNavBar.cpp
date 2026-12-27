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

	// The bar slides in and out without a rebound.
	constexpr float BarStiffness = 300.f;
	constexpr float BarDamping = 34.f;
	// The body lifts and leans with one small bounce: response 0.36 s, damping ratio 0.6.
	constexpr float BodyStiffness = 305.f;
	constexpr float BodyDamping = 21.f;
	constexpr float TestHoldSeconds = 3.f;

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
	AddToOverlay(Area, MakeSizeBox(Capture, 0.f, BarHeight + BottomMargin + TldmGlass::Margin), HAlign_Fill, VAlign_Bottom);

	// Look A: bent glass. One image draws the shadow, the bar and the lens.
	Lens.Count = TabCount;
	if (UMaterialInterface* Material = TldmGlass::LoadMaterial())
	{
		UMaterialInstanceDynamic* GlassMaterial = UMaterialInstanceDynamic::Create(Material, this);
		GlassImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		GlassImage->SetBrushFromMaterial(GlassMaterial);
		GlassImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		Glass.Image = GlassImage;
		Glass.Material = GlassMaterial;
		Glass.bDark = TldmColors::IsDark();
		Glass.LensRest = TldmColors::IsDark() ? 0.16f : 0.12f;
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
		AddToOverlay(BodyLayers, GlassImage, HAlign_Fill, VAlign_Fill, FMargin(-TldmGlass::Margin));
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
	const bool bBend = GlassImage && TldmGlass::ShouldBend();
	UE_LOG(LogTemp, Display, TEXT("TLDM glass bar: %s"), bBend ? TEXT("bent") : TEXT("frosted"));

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
	int32& TestMode = TldmGlass::TestMode();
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
		const FLinearColor Color = (i == Lens.Index) ? TldmColors::Heading() : TldmColors::Ink();
		if (TabIcons.IsValidIndex(i) && TabIcons[i]) { TabIcons[i]->SetColorAndOpacity(Color); }
		if (TabLabels.IsValidIndex(i) && TabLabels[i]) { TabLabels[i]->SetColorAndOpacity(FSlateColor(Color)); }
	}
}

// ---------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------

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
	if (Index != Lens.Index)
	{
		Lens.Select(Index);
		RefreshTabColors();
	}
}

void UTldmNavBar::SettleBody()
{
	SetSpringTarget(Body, FVector2D(1.f, 1.f), FVector2D::ZeroVector);
}

void UTldmNavBar::HandlePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
{
	FVector2D Scale, Offset;
	TldmGlass::Lean(Local, Size, Scale, Offset);
	switch (Event)
	{
	case ETldmPadEvent::Pressed:
		bTestStepped = false;
		HeldStill = 0.f;
		Lens.Press(Local, Size);
		SetSpringTarget(Body, Scale, Offset);
		break;

	case ETldmPadEvent::Moved:
		Lens.Move(Local, Size);
		SetSpringTarget(Body, Scale, Offset);
		break;

	case ETldmPadEvent::Released:
	{
		const int32 Under = Lens.Release(Local, Size);
		SettleBody();
		ATldmPlayerController* PC = GetAppController();
		if (bTestStepped)
		{
			// A long hold only switched the test look, so stay on the current page.
			const int32 Current = PC ? TabIndexOf(PC->GetCurrentScreen()) : INDEX_NONE;
			Lens.Select(Current == INDEX_NONE ? Under : Current);
		}
		else if (PC && PC->GetCurrentScreen() != Tabs[Under].Screen)
		{
			PC->ShowScreen(Tabs[Under].Screen);
		}
		break;
	}
	}
	RefreshTabColors();
}

void UTldmNavBar::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Tab positions follow the bar width, which is only known after layout.
	const float Width = Body ? static_cast<float>(Body->GetCachedGeometry().GetLocalSize().X) : 0.f;
	if (Width > 0.f && !FMath::IsNearlyEqual(Width, Lens.Width))
	{
		Lens.SetWidth(Width);
		FrostedPillSlot->SetSize(FVector2D(Width / TabCount - 2.f * PillInsetX, BarHeight - 2.f * PillInsetY));
	}

	// The bar has slid away: stop copying the screen.
	if (!bShown && Capture && Capture->IsVisible() && Bar->GetRenderTransform().Translation.Y > HideDistance - 4.f)
	{
		Capture->SetVisibility(ESlateVisibility::Collapsed);
	}

	if (Lens.bPressed && !Lens.bDragging && !bTestStepped)
	{
		HeldStill += InDeltaTime;
		if (HeldStill >= TestHoldSeconds)
		{
			bTestStepped = true;
			StepTestMode();
		}
	}

	Lens.Tick(InDeltaTime);
	if (FrostedPill && Frosted->IsVisible())
	{
		const float Grow = 1.f + 0.04f * Lens.Lift.Value;
		FWidgetTransform Transform;
		Transform.Translation = FVector2D(Lens.X.Value, 0.f);
		Transform.Scale = FVector2D(Grow * (1.f + Lens.Squash.Value), Grow * (1.f - Lens.Squash.Value * 0.5f));
		FrostedPill->SetRenderTransform(Transform);
	}
	Glass.Lens = Lens.GetRect(BarHeight, PillInsetX, PillInsetY);
	Glass.LensLift = Lens.Lift.Value;
	Glass.Glow.Value = Lens.Glow.Value;
	Glass.Touch = Lens.Touch;
	Glass.PushToMaterial();
}
