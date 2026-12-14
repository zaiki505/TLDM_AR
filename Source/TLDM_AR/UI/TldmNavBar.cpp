#include "UI/TldmNavBar.h"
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
#include "Components/VerticalBox.h"

namespace
{
	constexpr int32 TabCount = 3;
	constexpr float SideMargin = 28.f;
	constexpr float BottomMargin = 20.f;
	constexpr float PillInsetX = 8.f;
	constexpr float PillInsetY = 10.f;
	constexpr float HideDistance = 280.f;     // far enough to clear the gesture bar
	constexpr float DragThreshold = 14.f;     // finger travel before a press becomes a drag
	constexpr float GrabScale = 1.04f;        // the pill swells a little under the finger
	constexpr float MotionBlurPeak = 8.f;

	// Calmer springs than the buttons: damping ratio about 0.8 for the pill (one small overshoot)
	// and about 1.0 for the bar sliding in and out (no rebound).
	constexpr float PillStiffness = 420.f;
	constexpr float PillDamping = 33.f;
	constexpr float BarStiffness = 300.f;
	constexpr float BarDamping = 34.f;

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

	MotionBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
	MotionBlur->SetBlurStrength(0.f);
	MotionBlur->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Root, MotionBlur, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass());
	Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToCanvas(Root, Safe, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	UOverlay* Area = MakeOverlay();
	Area->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Safe->AddChild(Area);

	// Layer 1: the sliding highlight pill.
	PillCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	PillCanvas->SetVisibility(ESlateVisibility::HitTestInvisible);
	Pill = MakeBox(TldmColors::GlassPill(), 999.f, FMargin(0.f));
	PillSlot = AddToCanvas(PillCanvas, Pill, FAnchors(0.f, 0.f), FMargin(PillInsetX, PillInsetY, 100.f, BarHeight - 2.f * PillInsetY));

	// Layer 2: icons and labels (drawn, not touched).
	UHorizontalBox* Row = MakeHBox();
	Row->SetVisibility(ESlateVisibility::HitTestInvisible);
	for (const FTabInfo& Tab : Tabs)
	{
		UVerticalBox* Item = MakeVBox();
		UImage* Icon = MakeIcon(Tab.Icon, 46.f, TldmColors::Muted());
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

	// Layer 3: one touch surface for the whole bar, so a drag can cross tabs.
	UTldmTouchPad* Pad = MakeTouchPad();
	Pad->OnPad = [this](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size) { HandlePad(Event, Local, Size); };

	UOverlay* Inner = MakeOverlay();
	AddToOverlay(Inner, PillCanvas, HAlign_Fill, VAlign_Fill);
	AddToOverlay(Inner, Row, HAlign_Fill, VAlign_Fill);
	AddToOverlay(Inner, Pad, HAlign_Fill, VAlign_Fill);

	USizeBox* Sized = MakeSizeBox(MakeGlass(Inner, 999.f, FMargin(0.f)), 0.f, BarHeight);
	Bar = Sized;
	AddToOverlay(Area, Sized, HAlign_Fill, VAlign_Bottom, FMargin(SideMargin, 0.f, SideMargin, BottomMargin));

	// Start hidden below the screen; the controller reveals it on the first tab page.
	SetSpringFeel(Bar, BarStiffness, BarDamping);
	SetSpringFeel(Pill, PillStiffness, PillDamping);
	SnapSpring(Bar, FVector2D(1.f, 1.f), FVector2D(0.f, HideDistance));
	Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
	RefreshTabColors();
}

float UTldmNavBar::GetTabWidth() const
{
	const float Width = PillCanvas ? static_cast<float>(PillCanvas->GetCachedGeometry().GetLocalSize().X) : 0.f;
	return Width / TabCount;
}

void UTldmNavBar::RefreshTabColors()
{
	for (int32 i = 0; i < TabCount; ++i)
	{
		const FLinearColor Color = (i == ActiveIndex) ? TldmColors::Heading() : TldmColors::Muted();
		if (TabIcons.IsValidIndex(i) && TabIcons[i]) { TabIcons[i]->SetColorAndOpacity(Color); }
		if (TabLabels.IsValidIndex(i) && TabLabels[i]) { TabLabels[i]->SetColorAndOpacity(FSlateColor(Color)); }
	}
}

void UTldmNavBar::MovePillTo(int32 Index, bool bBounce)
{
	ActiveIndex = FMath::Clamp(Index, 0, TabCount - 1);
	PillOffset = FVector2D(ActiveIndex * GetTabWidth(), 0.f);
	SetSpringTarget(Pill, FVector2D(1.f, 1.f), PillOffset);
	if (bBounce)
	{
		KickSpring(Pill, FVector2D(0.35f, -0.2f)); // a slight squash as it lands
	}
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
	}
	if (Index != ActiveIndex)
	{
		MovePillTo(Index, true);
	}
}

void UTldmNavBar::PulseMotionBlur(float Duration)
{
	BlurDuration = FMath::Max(Duration, 0.05f);
	BlurTime = 0.f;
}

void UTldmNavBar::HandlePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
{
	const float TabWidth = static_cast<float>(Size.X) / TabCount;
	const float X = static_cast<float>(Local.X);
	switch (Event)
	{
	case ETldmPadEvent::Pressed:
		bPressed = true;
		bDragging = false;
		PressX = LastDragX = X;
		SetSpringTarget(Pill, FVector2D(GrabScale, GrabScale), PillOffset);
		break;

	case ETldmPadEvent::Moved:
	{
		if (!bDragging && FMath::Abs(X - PressX) > DragThreshold)
		{
			bDragging = true;
		}
		if (!bDragging)
		{
			break;
		}
		// Pill centre follows the finger; the spring adds the lag and wobble.
		const float MaxOffset = static_cast<float>(Size.X) - TabWidth;
		PillOffset.X = FMath::Clamp(X - TabWidth * 0.5f, 0.f, MaxOffset);
		const float Stretch = FMath::Clamp(FMath::Abs(X - LastDragX) / 40.f, 0.f, 1.f) * 0.2f;
		SetSpringTarget(Pill, FVector2D(GrabScale + Stretch, GrabScale - Stretch * 0.5f), PillOffset);
		LastDragX = X;
		SinceLastMove = 0.f;

		// Highlight the tab under the finger while dragging.
		const int32 Hover = FMath::Clamp(FMath::FloorToInt(X / TabWidth), 0, TabCount - 1);
		if (Hover != ActiveIndex)
		{
			ActiveIndex = Hover;
			RefreshTabColors();
		}
		break;
	}

	case ETldmPadEvent::Released:
	{
		bPressed = false;
		bDragging = false;
		const int32 Index = FMath::Clamp(FMath::FloorToInt(X / TabWidth), 0, TabCount - 1);
		MovePillTo(Index, true);
		ATldmPlayerController* PC = GetAppController();
		if (PC && PC->GetCurrentScreen() != Tabs[Index].Screen)
		{
			PC->ShowScreen(Tabs[Index].Screen);
		}
		break;
	}
	}
}

void UTldmNavBar::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Pill size follows the bar width, which is only known after layout.
	const float CanvasWidth = PillCanvas ? static_cast<float>(PillCanvas->GetCachedGeometry().GetLocalSize().X) : 0.f;
	if (CanvasWidth > 0.f && !FMath::IsNearlyEqual(CanvasWidth, LastCanvasWidth))
	{
		LastCanvasWidth = CanvasWidth;
		const float TabWidth = CanvasWidth / TabCount;
		if (PillSlot)
		{
			PillSlot->SetSize(FVector2D(TabWidth - 2.f * PillInsetX, BarHeight - 2.f * PillInsetY));
		}
		PillOffset = FVector2D(ActiveIndex * TabWidth, 0.f);
		if (!bPillPlaced)
		{
			bPillPlaced = true;
			SnapSpring(Pill, FVector2D(1.f, 1.f), PillOffset);
		}
		else
		{
			SetSpringTarget(Pill, FVector2D(1.f, 1.f), PillOffset);
		}
	}

	// Relax the stretch when the finger pauses mid-drag.
	if (bDragging)
	{
		SinceLastMove += InDeltaTime;
		if (SinceLastMove > 0.06f)
		{
			SetSpringTarget(Pill, FVector2D(GrabScale, GrabScale), PillOffset);
		}
	}

	if (BlurTime >= 0.f && MotionBlur)
	{
		BlurTime += InDeltaTime;
		const float Alpha = BlurTime / BlurDuration;
		if (Alpha >= 1.f)
		{
			BlurTime = -1.f;
			MotionBlur->SetBlurStrength(0.f);
			MotionBlur->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			// The slide eases out, so it moves fastest early on: peak the blur at a quarter of the way.
			MotionBlur->SetBlurStrength(MotionBlurPeak * FMath::Sin(PI * FMath::Sqrt(Alpha)));
			MotionBlur->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}
