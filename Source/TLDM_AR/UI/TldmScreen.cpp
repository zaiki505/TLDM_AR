#include "UI/TldmScreen.h"
#include "UI/TldmTouchPad.h"
#include "UI/TldmBackdropCapture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AR/TldmColors.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SafeZone.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/ArrangedChildren.h"
#include "Framework/Application/SlateUser.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Blueprint/WidgetLayoutLibrary.h"

namespace
{
	/** Radius at or above this means "pill": fully rounded ends whatever the widget's height. */
	constexpr int32 CopyFrames = 3;          // a copy of the screen is ready this many frames after it is switched on
	constexpr float PillRadius = 999.f;

	/**
	 * A huge fixed corner radius (larger than half the widget) draws nothing on some mobile GPUs,
	 * which is why pills vanished on the phone. HalfHeightRadius asks Slate for a true pill instead.
	 */
	void MakePill(FSlateBrush& Brush)
	{
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	}

	FSlateBrush MakeBrush(const FLinearColor& Color, float Radius)
	{
		if (Radius <= 0.f)
		{
			return FSlateColorBrush(Color);
		}
		FSlateBrush Brush = FSlateRoundedBoxBrush(Color, Radius >= PillRadius ? 0.f : Radius);
		if (Radius >= PillRadius)
		{
			MakePill(Brush);
		}
		return Brush;
	}

	FLinearColor Darken(const FLinearColor& Color, float Factor)
	{
		return FLinearColor(Color.R * Factor, Color.G * Factor, Color.B * Factor, Color.A);
	}
}

FSlateFontInfo TldmUI::Font(ETldmFont Face, float Px)
{
	// Read straight from the .ttf files, the way the engine reads its own fonts, so no font assets are needed.
	static const TCHAR* const Files[] = { TEXT("Text"), TEXT("TextBold"), TEXT("Title"), TEXT("Number") };
	static TSharedPtr<const FCompositeFont> Loaded[UE_ARRAY_COUNT(Files)];
	const int32 Index = static_cast<int32>(Face);
	const float Size = FMath::RoundToFloat(Px * UnitsPerDp * 72.f / 96.f); // Slate counts letters at 96 dpi
	if (!Loaded[Index].IsValid())
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("UI/Fonts") / (FString(Files[Index]) + TEXT(".ttf"));
		if (!IFileManager::Get().FileExists(*Path))
		{
			UE_LOG(LogTemp, Warning, TEXT("Font not found: %s"), *Path);
			return FCoreStyle::GetDefaultFontStyle(Face == ETldmFont::Text ? "Regular" : "Bold", Size);
		}
		Loaded[Index] = MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}
	return FSlateFontInfo(Loaded[Index], Size);
}

void UTldmScreen::InitScreen(ATldmPlayerController* InController)
{
	AppController = InController;
}

namespace
{
	constexpr float FadeSeconds = 0.28f;
	constexpr float SlideSeconds = 0.38f;
	constexpr float PushSeconds = 0.45f;
	constexpr float RiseDistance = 36.f;
	/** The page underneath moves a little the other way, which reads as depth (parallax). */
	constexpr float UnderParallax = 0.28f;

	constexpr float ElasticStiffness = 420.f;
	constexpr float ElasticDamping = 16.f;    // about 0.4 of critical: two or three visible swings
	constexpr float ElasticMinHold = 0.09f;   // seconds, so that a quick tap still shows
	constexpr float SegmentedHeight = Dp(52.f);
	constexpr float SegmentedRadius = Dp(16.f);
	constexpr float SegmentedInset = Dp(2.f);
	constexpr float ScrollEdgeHeight = 72.f;

	constexpr float GlassBlurStrength = 14.f;

	float EaseOutQuart(float T)
	{
		const float U = 1.f - FMath::Clamp(T, 0.f, 1.f);
		return 1.f - U * U * U * U;
	}

	bool IsSlide(ETldmTransition Transition)
	{
		return Transition == ETldmTransition::SlideForward || Transition == ETldmTransition::SlideBack;
	}
}

void UTldmScreen::PlayEnter(ETldmTransition Transition)
{
	ActiveTransition = Transition;
	bExiting = false;
	if (Transition == ETldmTransition::None || Transition == ETldmTransition::Auto)
	{
		TransitionTime = -1.f;
		ApplyTransition(1.f);
		return;
	}
	TransitionTime = 0.f;
	ApplyTransition(0.f);
}

void UTldmScreen::PlayExit(ETldmTransition Transition)
{
	// An exiting page must not take taps meant for the page that replaces it.
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ActiveTransition = Transition;
	bExiting = true;
	if (Transition == ETldmTransition::None || Transition == ETldmTransition::Auto)
	{
		EndPush();
		RemoveFromParent();
		return;
	}
	TransitionTime = 0.f;
}

void UTldmScreen::PlayPush(UTldmScreen* Leaving, bool bForward)
{
	const float Side = (bForward ? 1.f : -1.f) * GetPageWidth();
	PushStart = Side;
	if (Leaving)
	{
		PushStart += static_cast<float>(Leaving->GetRenderTransform().Translation.X); // it may still be moving
		if (Leaving->EdgeShadow)
		{
			Leaving->EdgeShadow->SetVisibility(ESlateVisibility::Collapsed);
		}
		PushPartner = Leaving;
		PartnerSide = -Side;
		Leaving->SetVisibility(ESlateVisibility::HitTestInvisible);
		Leaving->SetRenderOpacity(1.f);
		Leaving->ActiveTransition = ETldmTransition::None;
		Leaving->TransitionTime = -1.f;
		Leaving->bExiting = true;
		Leaving->PushDriver = this;
	}
	ActiveTransition = bForward ? ETldmTransition::PushForward : ETldmTransition::PushBack;
	bExiting = false;
	TransitionTime = 0.f;
	ApplyPush(PushStart);
}

void UTldmScreen::ApplyPush(float Offset)
{
	PushOffset = Offset;
	SetRenderTranslation(FVector2D(Offset, 0.f));
	if (UTldmScreen* Partner = PushPartner.Get())
	{
		Partner->ApplyPush(Offset + PartnerSide);
	}
}

void UTldmScreen::EndPush()
{
	PushOffset = 0.f;
	if (UTldmScreen* Partner = PushPartner.Get())
	{
		PushPartner.Reset();
		Partner->EndPush(); // it may still have a page of its own in tow
		Partner->RemoveFromParent();
	}
}

float UTldmScreen::GetPageWidth() const
{
	// Viewport size in slate units, so the slide covers exactly one screen width at any DPI.
	const float Scale = UWidgetLayoutLibrary::GetViewportScale(this);
	const FVector2D Size = UWidgetLayoutLibrary::GetViewportSize(const_cast<UTldmScreen*>(this));
	if (Scale > 0.f && Size.X > 0.f)
	{
		return static_cast<float>(Size.X) / Scale;
	}
	const float Cached = static_cast<float>(GetCachedGeometry().GetLocalSize().X);
	return Cached > 0.f ? Cached : 1080.f;
}

void UTldmScreen::ApplyTransition(float Alpha)
{
	// Alpha 0 -> 1 is the progress of the current enter or exit.
	// Slide-over: the page on top covers the whole screen width; the page under it shifts slightly.
	const float Eased = EaseOutQuart(Alpha);
	const float Width = GetPageWidth();
	float Opacity = 1.f;
	FVector2D Offset = FVector2D::ZeroVector;
	bool bOnTop = false;

	switch (ActiveTransition)
	{
	case ETldmTransition::SlideForward:
		// New page slides in from the right over the old one.
		bOnTop = !bExiting;
		Offset.X = bExiting ? -UnderParallax * Width * Eased : Width * (1.f - Eased);
		break;
	case ETldmTransition::SlideBack:
		// Old page slides away to the right, uncovering the new one underneath.
		bOnTop = bExiting;
		Offset.X = bExiting ? Width * Eased : -UnderParallax * Width * (1.f - Eased);
		break;
	case ETldmTransition::Rise:
		Opacity = bExiting ? 1.f - Eased : Eased;
		Offset.Y = bExiting ? 0.f : RiseDistance * (1.f - Eased);
		break;
	default:
		Opacity = bExiting ? 1.f - Eased : Eased;
		break;
	}
	if (bExiting)
	{
		// A page that leaves in the middle of a push starts from where it is and keeps its neighbour.
		Offset.X += PushOffset * (1.f - Eased);
		if (UTldmScreen* Partner = PushPartner.Get())
		{
			Partner->SetRenderOpacity(Opacity);
			Partner->ApplyPush(static_cast<float>(Offset.X) + PartnerSide);
		}
	}
	SetRenderOpacity(Opacity);
	SetRenderTranslation(Offset);

	if (EdgeShadow)
	{
		EdgeShadow->SetVisibility(bOnTop && Alpha < 1.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UTldmScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TickElastic(InDeltaTime);
	TickSprings(InDeltaTime);
	TickSegmented(InDeltaTime);
	TickSliders(InDeltaTime); // before the glass, which sends the lens to the material
	TickGlass(InDeltaTime);
	TickScrollEdges();

	if (bExiting && PushDriver.IsStale())
	{
		RemoveFromParent(); // nobody is left to move this page out
		return;
	}
	if (TransitionTime < 0.f)
	{
		return;
	}
	if (ActiveTransition == ETldmTransition::PushForward || ActiveTransition == ETldmTransition::PushBack)
	{
		// Building the new page takes one long frame. It must not swallow the start of the movement.
		TransitionTime += FMath::Min(InDeltaTime, 1.f / 30.f);
		const float Progress = TransitionTime / PushSeconds;
		ApplyPush(PushStart * (1.f - EaseOutQuart(Progress)));
		if (Progress >= 1.f)
		{
			TransitionTime = -1.f;
			EndPush();
		}
		return;
	}
	TransitionTime += InDeltaTime;
	const float Alpha = TransitionTime / (IsSlide(ActiveTransition) ? SlideSeconds : FadeSeconds);
	ApplyTransition(Alpha);
	if (Alpha >= 1.f)
	{
		TransitionTime = -1.f;
		if (bExiting)
		{
			EndPush();
			RemoveFromParent();
		}
	}
}

// ---------------------------------------------------------------------------
// Springs
// ---------------------------------------------------------------------------

FTldmSpringState& UTldmScreen::FindOrAddSpring(UWidget* Widget)
{
	for (FTldmSpringState& State : Springs)
	{
		if (State.Widget.Get() == Widget)
		{
			return State;
		}
	}
	Springs.RemoveAll([](const FTldmSpringState& State) { return !State.Widget.IsValid(); });
	FTldmSpringState& NewState = Springs.AddDefaulted_GetRef();
	NewState.Widget = Widget;
	return NewState;
}

void UTldmScreen::SetSpringTarget(UWidget* Widget, const FVector2D& Scale, const FVector2D& Offset)
{
	if (!Widget)
	{
		return;
	}
	FTldmSpringState& State = FindOrAddSpring(Widget);
	State.ScaleTarget = Scale;
	State.OffsetTarget = Offset;
	State.bSettled = false;
}

void UTldmScreen::KickSpring(UWidget* Widget, const FVector2D& ScaleVelocity)
{
	if (!Widget)
	{
		return;
	}
	FTldmSpringState& State = FindOrAddSpring(Widget);
	State.ScaleVelocity += ScaleVelocity;
	State.bSettled = false;
}

void UTldmScreen::SetSpringFeel(UWidget* Widget, float Stiffness, float Damping)
{
	if (!Widget)
	{
		return;
	}
	FTldmSpringState& State = FindOrAddSpring(Widget);
	State.Stiffness = Stiffness;
	State.Damping = Damping;
}

void UTldmScreen::SnapSpring(UWidget* Widget, const FVector2D& Scale, const FVector2D& Offset)
{
	if (!Widget)
	{
		return;
	}
	FTldmSpringState& State = FindOrAddSpring(Widget);
	State.Scale = State.ScaleTarget = Scale;
	State.Offset = State.OffsetTarget = Offset;
	State.ScaleVelocity = State.OffsetVelocity = FVector2D::ZeroVector;
	State.bSettled = true;
	FWidgetTransform Transform = Widget->GetRenderTransform();
	Transform.Scale = Scale;
	Transform.Translation = Offset;
	Widget->SetRenderTransform(Transform);
}

void UTldmScreen::TickSprings(float DeltaTime)
{
	// Fixed small steps keep the spring stable when a frame takes long (for example while a page loads).
	const float Step = 1.f / 120.f;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaTime / Step), 1, 8);
	const float Dt = FMath::Min(DeltaTime, Step * 8.f) / Steps;

	for (FTldmSpringState& State : Springs)
	{
		UWidget* Widget = State.Widget.Get();
		if (!Widget || State.bSettled)
		{
			continue;
		}
		for (int32 i = 0; i < Steps; ++i)
		{
			State.ScaleVelocity += ((State.ScaleTarget - State.Scale) * State.Stiffness - State.ScaleVelocity * State.Damping) * Dt;
			State.Scale += State.ScaleVelocity * Dt;
			State.OffsetVelocity += ((State.OffsetTarget - State.Offset) * State.Stiffness - State.OffsetVelocity * State.Damping) * Dt;
			State.Offset += State.OffsetVelocity * Dt;
		}
		const bool bScaleRest = (State.Scale - State.ScaleTarget).GetAbsMax() < 0.001f && State.ScaleVelocity.GetAbsMax() < 0.01f;
		const bool bOffsetRest = (State.Offset - State.OffsetTarget).GetAbsMax() < 0.1f && State.OffsetVelocity.GetAbsMax() < 1.f;
		if (bScaleRest && bOffsetRest)
		{
			State.Scale = State.ScaleTarget;
			State.Offset = State.OffsetTarget;
			State.ScaleVelocity = FVector2D::ZeroVector;
			State.OffsetVelocity = FVector2D::ZeroVector;
			State.bSettled = true;
		}
		// Keep any rotation the widget already has (the helm wheel turns with its own angle).
		FWidgetTransform Transform = Widget->GetRenderTransform();
		Transform.Scale = State.Scale;
		Transform.Translation = State.Offset;
		Widget->SetRenderTransform(Transform);
	}
}

void UTldmScreen::ReleaseElastic(UWidget* Visual, const FVector2D& Size)
{
	if (!Visual)
	{
		return;
	}
	SetSpringTarget(Visual, FVector2D(1.f, 1.f));
	// The sides swing against each other by about this many units, whatever the size of the button.
	constexpr float Swing = 5.f;
	const float Speed = FMath::Sqrt(ElasticStiffness);
	KickSpring(Visual, FVector2D(-FMath::Min(Swing / FMath::Max(Size.X, 1.0), 0.05), FMath::Min(Swing / FMath::Max(Size.Y, 1.0), 0.05)) * Speed);
	if (FTldmGlassPiece* Glass = FindGlass(Visual))
	{
		Glass->Glow.Target = 0.f;
	}
}

void UTldmScreen::TickElastic(float DeltaTime)
{
	Elastics.RemoveAll([](const FTldmElastic& Entry) { return !Entry.Button.IsValid() || !Entry.Visual.IsValid(); });
	for (FTldmElastic& Entry : Elastics)
	{
		if (!Entry.bHeld)
		{
			continue;
		}
		UWidget* Visual = Entry.Visual.Get();
		UButton* Button = Entry.Button.Get();
		const FGeometry& Geometry = Visual->GetCachedGeometry();
		const FVector2D Size(Geometry.GetLocalSize());
		const FTldmSpringState& Spring = FindOrAddSpring(Visual);
		const FVector2D Scale = Spring.Scale;
		const FVector2D Offset = Spring.Offset;
		// The button's own stretch must not move the point that causes it, so everything is measured on the button at rest.
		auto AtRest = [&](const FVector2D& Screen)
		{
			return (FVector2D(Geometry.AbsoluteToLocal(Screen)) - Size * 0.5) * Scale + Offset + Size * 0.5;
		};
		const FVector2D Place = FVector2D(Geometry.LocalToAbsolute(Size * 0.5))
			/ FMath::Max(static_cast<double>(Geometry.GetAccumulatedLayoutTransform().GetScale()), 0.01) - Offset;

		// ---- Where is the finger? ----
		const FSlateApplication& Slate = FSlateApplication::Get();
		const TSharedPtr<const FSlateUser> User = Slate.GetCursorUser();
		bool bDown = false;
		FVector2D At = FVector2D::ZeroVector;
		if (User.IsValid() && !(Entry.bTracking && Entry.Finger == INDEX_NONE))
		{
			for (int32 Finger = 0; Finger < 10 && !bDown; ++Finger)
			{
				const FVector2D Screen(User->GetPointerPosition(Finger));
				if (Screen.IsZero() || (Entry.bTracking && Finger != Entry.Finger)) // zero: this finger is not down
				{
					continue;
				}
				At = AtRest(Screen);
				const float Slack = 28.f; // for thumbs
				if (Entry.bTracking || (At.X > -Slack && At.Y > -Slack && At.X < Size.X + Slack && At.Y < Size.Y + Slack))
				{
					bDown = true;
					Entry.Finger = Finger;
				}
			}
		}
		if (!bDown && Entry.Finger == INDEX_NONE && Slate.GetPressedMouseButtons().Contains(EKeys::LeftMouseButton))
		{
			bDown = true;
			At = AtRest(FVector2D(Slate.GetCursorPos()));
		}
		if (bDown && !Entry.bTracking)
		{
			Entry.bTracking = true;
			Entry.Press = At;
			Entry.Place = Place;
		}

		Entry.Held += DeltaTime;
		// When the button moves on the screen, the page is scrolling or leaving, and the finger is no longer about it.
		const bool bMoved = Entry.bTracking && FVector2D::Distance(Place, Entry.Place) > 8.0;
		if (bMoved || (!bDown && Entry.Held >= ElasticMinHold))
		{
			// A quick flick leaves the button before it hears of the move, and then it goes on calling itself pressed.
			if (Button->IsPressed())
			{
				if (const TSharedPtr<SWidget> SlateButton = Button->GetCachedWidget())
				{
					SlateButton->OnMouseCaptureLost(FCaptureLostEvent(0, 0)); // makes it let go, so the next press counts as new
				}
			}
			Entry.bHeld = false;
			ReleaseElastic(Visual, Size);
			continue;
		}

		FVector2D TargetScale, TargetOffset;
		TldmGlass::Stretch(bDown ? At - Entry.Press : FVector2D::ZeroVector, Size, TargetScale, TargetOffset);
		SetSpringTarget(Visual, TargetScale, TargetOffset);
		FTldmGlassPiece* Glass = FindGlass(Visual);
		if (Glass)
		{
			Glass->Glow.Target = 1.f;
			if (bDown)
			{
				Glass->Touch = At - Size * 0.5;
			}
		}
	}
}

UWidget* UTldmScreen::MakeLiquid(UWidget* Visual, UButton* ClickTarget, const FMargin& Inset)
{
	UOverlay* Stack = MakeOverlay();
	AddToOverlay(Stack, Visual, HAlign_Fill, VAlign_Fill, Inset);
	if (ClickTarget)
	{
		ClickTarget->SetVisibility(ESlateVisibility::HitTestInvisible); // The pad takes the input instead.
		Elastics.RemoveAll([ClickTarget](const FTldmElastic& Entry) { return Entry.Button.Get() == ClickTarget; });
	}

	TWeakObjectPtr<UWidget> WeakVisual(Visual);
	TWeakObjectPtr<UButton> WeakButton(ClickTarget);
	TSharedRef<FVector2D> PressPoint = MakeShared<FVector2D>(FVector2D::ZeroVector);

	UTldmTouchPad* Pad = MakeTouchPad();
	Pad->OnPad = [this, WeakVisual, WeakButton, PressPoint](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		UWidget* Target = WeakVisual.Get();
		FVector2D Scale, Offset;
		FTldmGlassPiece* Glass = FindGlass(Target);
		if (Glass)
		{
			Glass->Touch = Local - Size * 0.5;
		}
		switch (Event)
		{
		case ETldmPadEvent::Pressed:
			*PressPoint = Local;
			SetSpringFeel(Target, ElasticStiffness, ElasticDamping);
			TldmGlass::Stretch(FVector2D::ZeroVector, Size, Scale, Offset);
			SetSpringTarget(Target, Scale, Offset);
			if (Glass) { Glass->Glow.Target = 1.f; }
			break;

		case ETldmPadEvent::Moved:
			TldmGlass::Stretch(Local - *PressPoint, Size, Scale, Offset);
			SetSpringTarget(Target, Scale, Offset);
			break;

		case ETldmPadEvent::Released:
		{
			ReleaseElastic(Target, Size);
			// Counts as a tap if the finger lifts over the button, with some slack for thumbs.
			const float Slack = 28.f;
			const bool bInside = Local.X > -Slack && Local.Y > -Slack && Local.X < Size.X + Slack && Local.Y < Size.Y + Slack;
			if (bInside && WeakButton.IsValid())
			{
				WeakButton->OnClicked.Broadcast(); // Last: the click may rebuild this part of the UI.
			}
			break;
		}
		}
	};
	AddToOverlay(Stack, Pad, HAlign_Fill, VAlign_Fill);
	return Stack;
}

// ---------------------------------------------------------------------------
// Glass
// ---------------------------------------------------------------------------

UWidget* UTldmScreen::MakeGlass(UWidget* Content, float Radius, const FMargin& InPadding, bool bDarkTone)
{
	const bool bPill = Radius >= PillRadius;
	const FLinearColor Tint = TldmColors::GlassTint(bDarkTone);

	UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
	Blur->SetBlurStrength(GlassBlurStrength);
	Blur->SetApplyAlphaToBlur(true);
	Blur->SetPadding(FMargin(0.f));
	Blur->SetHorizontalAlignment(HAlign_Fill);
	Blur->SetVerticalAlignment(VAlign_Fill);
	// Devices that cannot blur draw this instead: the same tint, nearly opaque, so text stays readable.
	FLinearColor Fallback = Tint;
	Fallback.A = 0.94f;
	Blur->SetLowQualityFallbackBrush(MakeBrush(Fallback, Radius));
	const int32 EntryIndex = GlassBlurs.AddDefaulted();
	GlassBlurs[EntryIndex].Blur = Blur;
	GlassBlurs[EntryIndex].Radius = bPill ? -1.f : Radius;
	Blur->SetCornerRadius(FVector4(0.f, 0.f, 0.f, 0.f)); // set properly once laid out (TickGlass)

	UOverlay* Layers = MakeOverlay();

	// Tint plus a thin rim in one brush.
	UBorder* Body = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush BodyBrush = FSlateRoundedBoxBrush(Tint, bPill ? 0.f : Radius, TldmColors::GlassRim(bDarkTone), 1.5f);
	if (bPill)
	{
		MakePill(BodyBrush);
	}
	Body->SetBrush(BodyBrush);
	Body->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddToOverlay(Layers, Body, HAlign_Fill, VAlign_Fill);


	if (Content)
	{
		AddToOverlay(Layers, Content, HAlign_Fill, VAlign_Fill, InPadding);
	}
	Blur->SetContent(Layers);
	return Blur;
}

UWidget* UTldmScreen::MakeLiquidGlass(UWidget* Content, float Radius, const FMargin& InPadding, ETldmGlassKind Kind, bool bDarkTone, const FLinearColor& Tint)
{
	if (!TldmGlass::CanBend())
	{
		if (Kind == ETldmGlassKind::Inset || Tint.A > 0.f)
		{
			// A plain fill. The neutral one matches the round buttons the app shipped with.
			const FLinearColor Neutral = bDarkTone ? TldmColors::GlassButton() : TldmColors::GlassPill();
			return MakeBox(Tint.A > 0.f ? Tint.CopyWithNewOpacity(1.f) : Neutral, Radius, InPadding, Content);
		}
		return MakeGlass(Content, Radius, InPadding, bDarkTone);
	}
	return BuildGlass(Content, Radius, InPadding, Kind, bDarkTone, Tint);
}

UWidget* UTldmScreen::BuildGlass(UWidget* Content, float Radius, const FMargin& InPadding, ETldmGlassKind Kind, bool bDarkTone, const FLinearColor& Tint)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(TldmGlass::LoadMaterial(), this);
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Image->SetBrushFromMaterial(Material);
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);

	// The image is larger than the glass, so there is room for the shadow. It must not add to the desired size.
	Image->SetDesiredSizeOverride(FVector2D(1.f, 1.f));
	UOverlay* Layers = MakeOverlay();
	Layers->SetVisibility(ESlateVisibility::Visible); // a touch on the glass must not reach the scene below
	AddToOverlay(Layers, Image, HAlign_Fill, VAlign_Fill, FMargin(-TldmGlass::Margin));
	if (Content)
	{
		AddToOverlay(Layers, Content, HAlign_Fill, VAlign_Fill, InPadding);
	}

	FTldmGlassPiece& Piece = GlassPieces.AddDefaulted_GetRef();
	bNewGlass = true;
	Piece.Root = Layers;
	Piece.Image = Image;
	Piece.Material = Material;
	Piece.Radius = Radius >= PillRadius ? -1.f : Radius;
	Piece.bDark = bDarkTone;
	Piece.Kind = Kind;
	Piece.Tint = Tint;
	return Layers;
}

UWidget* UTldmScreen::MakePageGlass(UWidget* Content, float Radius, const FLinearColor& Page, const FLinearColor& Tint)
{
	if (!TldmGlass::LoadMaterial())
	{
		return MakeOutlineBox(Tint.A > 0.f ? Tint.CopyWithNewOpacity(1.f) : TldmColors::Plate(), TldmColors::Line(), Radius, FMargin(0.f), Content);
	}
	UWidget* Root = BuildGlass(Content, Radius, FMargin(0.f), ETldmGlassKind::Control, TldmColors::IsDark(), Tint);
	FindGlass(Root)->Page = Page.CopyWithNewOpacity(1.f);
	return Root;
}

UWidget* UTldmScreen::MakeGlassButton(UButton* Button, float Radius, const FLinearColor& Page, const FLinearColor& Tint)
{
	UWidget* Root = MakePageGlass(Button, Radius, Page, Tint);
	SetElasticVisual(Button, Root); // the glass moves, and the button inside it moves along
	return Root;
}

UWidget* UTldmScreen::MakeLiquidButton(UButton* Button, float Radius, const FLinearColor& Tint)
{
	UWidget* Root = MakeLiquidGlass(Button, Radius, FMargin(0.f), ETldmGlassKind::Control, Tint.A <= 0.f, Tint);
	SetElasticVisual(Button, Root);
	return Root;
}

void UTldmScreen::SetElasticVisual(const UButton* Button, UWidget* Visual)
{
	for (FTldmElastic& Entry : Elastics)
	{
		if (Entry.Button.Get() == Button)
		{
			Entry.Visual = Visual;
		}
	}
}

UTldmBackdropCapture* UTldmScreen::AddBackdropCapture(UCanvasPanel* Root)
{
	UTldmBackdropCapture* Capture = WidgetTree->ConstructWidget<UTldmBackdropCapture>(UTldmBackdropCapture::StaticClass());
	Capture->SetVisibility(TldmGlass::CanBend() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	AddToCanvas(Root, Capture, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	return Capture;
}

FTldmGlassPiece* UTldmScreen::FindGlass(const UWidget* Root)
{
	return Root ? GlassPieces.FindByPredicate([Root](const FTldmGlassPiece& Piece) { return Piece.Root.Get() == Root; }) : nullptr;
}

FTldmLensTop UTldmScreen::MakeLensTop(UOverlay* Layers, bool bDarkTone)
{
	FTldmLensTop Top;
	if (Layers && TldmGlass::CanBend())
	{
		// The copy reaches as far as a lifted lens. The lens only looks inward, so nothing further out is needed.
		UTldmBackdropCapture* Capture = WidgetTree->ConstructWidget<UTldmBackdropCapture>(UTldmBackdropCapture::StaticClass());
		Capture->SetVisibility(ESlateVisibility::Collapsed);
		AddToOverlay(Layers, Capture, HAlign_Fill, VAlign_Fill, FMargin(-32.f));
		UWidget* Glass = BuildGlass(nullptr, 999.f, FMargin(0.f), ETldmGlassKind::Control, bDarkTone, TldmColors::Clear());
		Glass->SetVisibility(ESlateVisibility::Collapsed);
		AddToOverlay(Layers, Glass, HAlign_Fill, VAlign_Fill);
		FTldmGlassPiece* Piece = FindGlass(Glass);
		Piece->bFreeShape = true;
		Piece->LensPart = ETldmLensPart::Lens;
		Piece->LensZoom = 0.14f;
		Top.Capture = Capture;
		Top.Glass = Glass;
	}
	return Top;
}

void UTldmScreen::AddLensTop(UWidget* Bar)
{
	const FTldmGlassPiece* Piece = FindGlass(Bar);
	if (!Piece)
	{
		return;
	}
	FTldmLensTop Top = MakeLensTop(Cast<UOverlay>(Bar), Piece->bDark);
	if (Top.Glass.IsValid())
	{
		Top.Bar = Bar;
		LensTops.Add(Top);
	}
}

void UTldmScreen::UpdateLensTop(FTldmLensTop& Top, FTldmGlassPiece& Bar, const FLinearColor& Tint)
{
	FTldmGlassPiece* Lens = FindGlass(Top.Glass.Get());
	if (!Lens || !Top.Capture.IsValid())
	{
		return;
	}
	const bool bLifted = Bar.LensLift > 0.01f && Bar.Lens.Z > 0.0;
	Top.Copies = bLifted ? Top.Copies + 1 : 0;
	const bool bReady = Top.Copies > CopyFrames;
	Top.Capture->SetVisibility(bLifted ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Top.Glass->SetVisibility(bLifted ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Top.Glass->SetRenderOpacity(bReady ? 1.f : 0.f);
	Bar.LensPart = bReady ? ETldmLensPart::Bar : ETldmLensPart::Both;
	Lens->Shape = Bar.Lens;
	Lens->Lens = Bar.Lens;
	Lens->LensCorner = Bar.LensCorner;
	Lens->LensLift = Bar.LensLift;
	Lens->LensTint = Tint;
	Lens->bDark = Bar.bDark;
	Lens->PushToMaterial();
}

void UTldmScreen::ShowPanel(UWidget* Panel, bool bShow, ESlateVisibility ShownAs)
{
	if (!Panel)
	{
		return;
	}
	const bool bWasShown = Panel->GetVisibility() != ESlateVisibility::Collapsed;
	if (bShow == bWasShown)
	{
		return;
	}
	Panel->SetVisibility(bShow ? ShownAs : ESlateVisibility::Collapsed);
	if (bShow)
	{
		SetSpringFeel(Panel, 322.f, 27.f); // response 0.35 s, damping ratio 0.75
		SnapSpring(Panel, FVector2D(0.9f, 0.9f), FVector2D::ZeroVector);
		SetSpringTarget(Panel, FVector2D(1.f, 1.f));
	}
}

void UTldmScreen::LayOutNewGlass()
{
	const TSharedPtr<SWidget> Root = GetCachedWidget();
	if (!Root)
	{
		return;
	}
	TMap<const SWidget*, FVector2D> Sizes;
	TFunction<void(const TSharedRef<SWidget>&, const FGeometry&)> Arrange = [&](const TSharedRef<SWidget>& Widget, const FGeometry& Geometry)
	{
		Sizes.Add(&Widget.Get(), FVector2D(Geometry.GetLocalSize()));
		FArrangedChildren Children(EVisibility::Visible);
		Widget->ArrangeChildren(Geometry, Children, true);
		for (int32 i = 0; i < Children.Num(); ++i)
		{
			Arrange(Children[i].Widget, Children[i].Geometry);
		}
	};
	const auto SizeOf = [&Sizes](const UWidget* Widget)
	{
		const TSharedPtr<SWidget> Slate = Widget ? Widget->GetCachedWidget() : nullptr;
		const FVector2D* Size = Slate ? Sizes.Find(Slate.Get()) : nullptr;
		return Size ? *Size : FVector2D::ZeroVector;
	};

	ForceLayoutPrepass();
	Arrange(Root.ToSharedRef(), GetCachedGeometry());
	for (const TWeakObjectPtr<UTextBlock>& Text : NewTexts)
	{
		const double Width = SizeOf(Text.Get()).X;
		if (Width > 0.0 && Text->GetCachedGeometry().GetLocalSize().X <= 0.0)
		{
			Text->SetWrapTextAt(static_cast<float>(Width));
			FixedTexts.Add(Text);
		}
	}
	NewTexts.Reset();
	if (FixedTexts.Num() > 0) // the line breaks change the heights
	{
		ForceLayoutPrepass();
		Sizes.Reset();
		Arrange(Root.ToSharedRef(), GetCachedGeometry());
	}
	for (FTldmGlassPiece& Piece : GlassPieces)
	{
		Piece.FirstSize = SizeOf(Piece.Image.Get());
	}
}

void UTldmScreen::TickGlass(float DeltaTime)
{
	GlassPieces.RemoveAll([](const FTldmGlassPiece& Piece) { return !Piece.Root.IsValid() || !Piece.Image.IsValid(); });
	LensTops.RemoveAll([](const FTldmLensTop& Top) { return !Top.Bar.IsValid() || !Top.Glass.IsValid(); });
	for (FTldmLensTop& Top : LensTops)
	{
		if (FTldmGlassPiece* Bar = FindGlass(Top.Bar.Get()))
		{
			// Paint (alpha 1) would hide the words under the lens.
			UpdateLensTop(Top, *Bar, Bar->LensTint.CopyWithNewOpacity(Bar->LensTint.A >= 1.f && Bar->Page.A >= 1.f ? 0.f : Bar->LensTint.A * 0.12f));
		}
	}
	for (const TWeakObjectPtr<UTextBlock>& Text : FixedTexts)
	{
		if (Text.IsValid()) { Text->SetWrapTextAt(0.f); } // laid out by now, so it follows its own width again
	}
	FixedTexts.Reset();
	if (bNewGlass && GetCachedGeometry().GetLocalSize().X > 0.0)
	{
		bNewGlass = false;
		LayOutNewGlass();
	}
	const float ScreenScale = static_cast<float>(GetCachedGeometry().GetAccumulatedLayoutTransform().GetScale());
	for (FTldmGlassPiece& Piece : GlassPieces)
	{
		Piece.Glow.Step(Piece.Glow.Target > 0.f ? 0.1f : 0.5f, 1.f, DeltaTime);
		Piece.PushToMaterial(ScreenScale);
	}

	GlassBlurs.RemoveAll([](const FTldmGlassBlur& Entry) { return !Entry.Blur.IsValid(); });
	for (FTldmGlassBlur& Entry : GlassBlurs)
	{
		const FGeometry& Geometry = Entry.Blur->GetCachedGeometry();
		const float Height = static_cast<float>(Geometry.GetLocalSize().Y);
		if (Height <= 0.f)
		{
			continue;
		}
		// The tint and rim are drawn in layout units, but the blur's corners are cut in pixels.
		// Without this scale the blur's corners come out too small and poke past the rim on a phone.
		const float LayoutRadius = Entry.Radius < 0.f ? Height * 0.5f : FMath::Min(Entry.Radius, Height * 0.5f);
		const float PixelRadius = LayoutRadius * static_cast<float>(Geometry.GetAccumulatedLayoutTransform().GetScale());
		if (!FMath::IsNearlyEqual(PixelRadius, Entry.LastApplied, 0.5f))
		{
			Entry.LastApplied = PixelRadius;
			Entry.Blur->SetCornerRadius(FVector4(PixelRadius, PixelRadius, PixelRadius, PixelRadius));
		}
	}
}

UTldmGameInstance* UTldmScreen::GetTldmGameInstance() const
{
	return AppController ? AppController->GetTldmGameInstance() : nullptr;
}

TSharedRef<SWidget> UTldmScreen::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		BuildUI(Root);

		// Soft shadow just left of the page, shown while this page slides over another one.
		UHorizontalBox* Shadow = MakeHBox();
		const float Alphas[] = { 0.025f, 0.05f, 0.09f };
		for (const float A : Alphas)
		{
			AddH(Shadow, MakeSizeBox(MakeBox(FLinearColor(0.f, 0.f, 0.f, A), 0.f, FMargin(0.f)), 10.f, 0.f), FMargin(0.f), false, VAlign_Fill);
		}
		Shadow->SetVisibility(ESlateVisibility::Collapsed);
		AddToCanvas(Root, Shadow, FAnchors(0.f, 0.f, 0.f, 1.f), FMargin(-30.f, 0.f, 30.f, 0.f));
		EdgeShadow = Shadow;
	}
	return Super::RebuildWidget();
}

// ---------------------------------------------------------------------------
// Builders
// ---------------------------------------------------------------------------

UTextBlock* UTldmScreen::MakeText(const FString& Text, float Px, const FLinearColor& Color, ETldmFont Face, bool bWrap, ETextJustify::Type Justify)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	Block->SetFont(TldmUI::Font(Face, Px));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(Justify);
	Block->SetAutoWrapText(bWrap);
	if (bWrap)
	{
		NewTexts.Add(Block);
	}
	return Block;
}

UBorder* UTldmScreen::MakeBox(const FLinearColor& Background, float Radius, const FMargin& InPadding, UWidget* Content)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Box->SetBrush(MakeBrush(Background, Radius));
	Box->SetPadding(InPadding);
	if (Content)
	{
		Box->SetContent(Content);
	}
	return Box;
}

UBorder* UTldmScreen::MakeOutlineBox(const FLinearColor& Background, const FLinearColor& Outline, float Radius, const FMargin& InPadding, UWidget* Content,
	float LineWidth)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush Brush = FSlateRoundedBoxBrush(Background, Radius >= PillRadius ? 0.f : Radius, Outline, LineWidth);
	Brush.OutlineSettings.bUseBrushTransparency = Background.A >= 1.f && Outline.A >= 1.f; // otherwise the line stays when the box fades
	if (Radius >= PillRadius)
	{
		MakePill(Brush);
	}
	Box->SetBrush(Brush);
	Box->SetPadding(InPadding);
	if (Content)
	{
		Box->SetContent(Content);
	}
	return Box;
}

UButton* UTldmScreen::MakeButton(UWidget* Content, const FLinearColor& Background, float Radius, const FMargin& InPadding, TFunction<void()> OnClick)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

	const FSlateBrush Normal = MakeBrush(Background, Radius);
	const FSlateBrush Pressed = MakeBrush(Background.A > 0.f ? Darken(Background, 0.82f) : FLinearColor(1.f, 1.f, 1.f, 0.08f), Radius);
	FButtonStyle Style;
	Style.SetNormal(Normal);
	Style.SetHovered(Normal);
	Style.SetPressed(Pressed);
	Style.SetDisabled(Normal);
	Style.SetNormalPadding(FMargin(0.f));
	Style.SetPressedPadding(FMargin(0.f));
	Button->SetStyle(Style);

	// PreciseTap: a drag that starts on a button scrolls the page instead of clicking.
	Button->SetTouchMethod(EButtonTouchMethod::PreciseTap);

	if (Content)
	{
		if (UButtonSlot* NewSlot = Cast<UButtonSlot>(Button->AddChild(Content)))
		{
			NewSlot->SetPadding(InPadding);
			NewSlot->SetHorizontalAlignment(HAlign_Fill);
			NewSlot->SetVerticalAlignment(VAlign_Center);
		}
	}

	UTldmClickProxy* Proxy = NewObject<UTldmClickProxy>(this);
	Proxy->OnClick = MoveTemp(OnClick);
	Proxies.Add(Proxy);
	Button->OnClicked.AddDynamic(Proxy, &UTldmClickProxy::HandleClick);

	FTldmElastic& Elastic = Elastics.AddDefaulted_GetRef();
	Elastic.Button = Button;
	Elastic.Visual = Button;
	TWeakObjectPtr<UButton> Weak(Button);
	Proxy->OnPress = [this, Weak]()
	{
		FTldmElastic* Entry = Elastics.FindByPredicate([&Weak](const FTldmElastic& Other) { return Other.Button == Weak; });
		if (Entry && !Entry->bHeld)
		{
			Entry->bHeld = true;
			Entry->bTracking = false;
			Entry->Finger = INDEX_NONE;
			Entry->Held = 0.f;
			SetSpringFeel(Entry->Visual.Get(), ElasticStiffness, ElasticDamping);
		}
	};
	Button->OnPressed.AddDynamic(Proxy, &UTldmClickProxy::HandlePress);
	return Button;
}

UImage* UTldmScreen::MakeIcon(const FString& Icon, float Size, const FLinearColor& Color)
{
	if (Icon.IsEmpty())
	{
		return nullptr;
	}
	UTldmGameInstance* GI = GetTldmGameInstance();
	UTexture2D* Texture = GI ? GI->GetIcon(Icon) : nullptr;
	if (!Texture)
	{
		return nullptr; // An empty brush would draw a white square, so show nothing instead.
	}
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FSlateBrush Brush;
	Brush.SetResourceObject(Texture);
	Brush.ImageSize = FVector2D(Size, Size);
	Brush.TintColor = FSlateColor(Color);
	Image->SetBrush(Brush);
	return Image;
}

UImage* UTldmScreen::MakePicture(const FString& Name, float Width, const FLinearColor& Tint)
{
	UTldmGameInstance* GI = GetTldmGameInstance();
	UTexture2D* Texture = GI ? GI->GetIcon(Name) : nullptr;
	if (!Texture)
	{
		return nullptr;
	}
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FSlateBrush Brush;
	Brush.SetResourceObject(Texture);
	Brush.ImageSize = FVector2D(Width, Width * Texture->GetSizeY() / FMath::Max(Texture->GetSizeX(), 1));
	Brush.TintColor = FSlateColor(Tint);
	Image->SetBrush(Brush);
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Image;
}

UWidget* UTldmScreen::MakeGradient(const FLinearColor& Top, const FLinearColor& Bottom)
{
	UOverlay* Area = MakeOverlay();
	Area->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddToOverlay(Area, MakeBox(Bottom, 0.f, FMargin(0.f)), HAlign_Fill, VAlign_Fill);
	if (UImage* Ramp = MakePicture(TEXT("ui/ramp"), 1.f, Top))
	{
		AddToOverlay(Area, Ramp, HAlign_Fill, VAlign_Fill);
	}
	return Area;
}

UWidget* UTldmScreen::MakeLabel(const FString& Icon, const FString& Label, float Px, const FLinearColor& Color, float IconSize)
{
	UHorizontalBox* Row = MakeHBox();
	UImage* IconImage = MakeIcon(Icon, IconSize, Color);
	if (IconImage)
	{
		AddH(Row, IconImage);
	}
	if (!Label.IsEmpty())
	{
		AddH(Row, MakeText(Label, Px, Color, ETldmFont::TextBold, false), FMargin(IconImage ? Dp(8.f) : 0.f, 0.f, 0.f, 0.f));
	}
	UOverlay* Middle = MakeOverlay();
	AddToOverlay(Middle, Row, HAlign_Center, VAlign_Center);
	return Middle;
}

UWidget* UTldmScreen::MakeStackedLabel(const FString& Icon, const FString& Label, float Px, float IconSize, const FLinearColor& Color,
	UImage** OutIcon, UTextBlock** OutLabel)
{
	UVerticalBox* Box = MakeVBox();
	UImage* IconImage = MakeIcon(Icon, IconSize, FLinearColor::White); // the colour is multiplied on, so it can change later
	if (IconImage)
	{
		IconImage->SetColorAndOpacity(Color);
		AddV(Box, IconImage, FMargin(0.f), HAlign_Center);
	}
	UTextBlock* Text = MakeText(Label, Px, Color, ETldmFont::TextBold, false, ETextJustify::Center);
	AddV(Box, Text, FMargin(0.f), HAlign_Center);
	if (OutIcon) { *OutIcon = IconImage; }
	if (OutLabel) { *OutLabel = Text; }
	return Box;
}

UWidget* UTldmScreen::MakeMainButton(const FString& Icon, const FString& Label, TFunction<void()> OnClick, bool bOverPicture)
{
	UButton* Button = MakeButton(MakeLabel(Icon, Label, 16.5f, TldmColors::OnBrass()), TldmColors::Clear(), Dp(14.f), FMargin(Dp(12.f), 0.f), MoveTemp(OnClick));
	return MakeSizeBox(bOverPicture ? MakeLiquidButton(Button, Dp(14.f), TldmColors::BrassGlass())
		: MakeGlassButton(Button, Dp(14.f), TldmColors::Page(), TldmColors::BrassGlass()), 0.f, Dp(50.f));
}

UWidget* UTldmScreen::MakePlainButton(const FString& Icon, const FString& Label, TFunction<void()> OnClick, const FLinearColor& Ink)
{
	UButton* Button = MakeButton(MakeLabel(Icon, Label, 16.5f, Ink), TldmColors::Clear(), Dp(14.f), FMargin(Dp(12.f), 0.f), MoveTemp(OnClick));
	return MakeSizeBox(MakeGlassButton(Button, Dp(14.f), TldmColors::Page()), 0.f, Dp(50.f));
}

UWidget* UTldmScreen::MakeBackButton(const FLinearColor& Page, TFunction<void()> OnClick)
{
	UButton* Button = MakeButton(MakeLabel(TEXT("back"), FString(), 0.f, TldmColors::Ink(), Dp(24.f)), TldmColors::Clear(), Dp(24.f), FMargin(0.f), MoveTemp(OnClick));
	return MakeSizeBox(MakeGlassButton(Button, 999.f, Page), Dp(48.f), Dp(48.f));
}

UVerticalBox* UTldmScreen::MakeVBox()
{
	return WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
}

UHorizontalBox* UTldmScreen::MakeHBox()
{
	return WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
}

USizeBox* UTldmScreen::MakeSizeBox(UWidget* Content, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	if (Width > 0.f) { Box->SetWidthOverride(Width); }
	if (Height > 0.f) { Box->SetHeightOverride(Height); }
	if (Content) { Box->AddChild(Content); }
	return Box;
}

USpacer* UTldmScreen::MakeSpacer(float Width, float Height)
{
	USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	Spacer->SetSize(FVector2D(Width, Height));
	return Spacer;
}

UOverlay* UTldmScreen::MakeOverlay()
{
	return WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
}

UTldmTouchPad* UTldmScreen::MakeTouchPad()
{
	return CreateWidget<UTldmTouchPad>(this, UTldmTouchPad::StaticClass());
}

UVerticalBoxSlot* UTldmScreen::AddV(UVerticalBox* Box, UWidget* Child, const FMargin& InPadding, EHorizontalAlignment HAlign, bool bFill)
{
	UVerticalBoxSlot* NewSlot = Box->AddChildToVerticalBox(Child);
	NewSlot->SetPadding(InPadding);
	NewSlot->SetHorizontalAlignment(HAlign);
	if (bFill)
	{
		NewSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	return NewSlot;
}

UHorizontalBoxSlot* UTldmScreen::AddH(UHorizontalBox* Box, UWidget* Child, const FMargin& InPadding, bool bFill, EVerticalAlignment VAlign)
{
	UHorizontalBoxSlot* NewSlot = Box->AddChildToHorizontalBox(Child);
	NewSlot->SetPadding(InPadding);
	NewSlot->SetVerticalAlignment(VAlign);
	if (bFill)
	{
		NewSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	return NewSlot;
}

UHorizontalBoxSlot* UTldmScreen::AddShare(UHorizontalBox* Box, UWidget* Child, float Share, const FMargin& InPadding)
{
	UHorizontalBoxSlot* NewSlot = AddH(Box, Child, InPadding, true);
	FSlateChildSize Size(ESlateSizeRule::Fill);
	Size.Value = Share;
	NewSlot->SetSize(Size);
	return NewSlot;
}

UCanvasPanelSlot* UTldmScreen::AddToCanvas(UCanvasPanel* Canvas, UWidget* Child, const FAnchors& Anchors, const FMargin& Offsets,
	const FVector2D& Alignment, bool bAutoSize)
{
	UCanvasPanelSlot* NewSlot = Canvas->AddChildToCanvas(Child);
	NewSlot->SetAnchors(Anchors);
	NewSlot->SetOffsets(Offsets);
	NewSlot->SetAlignment(Alignment);
	NewSlot->SetAutoSize(bAutoSize);
	return NewSlot;
}

UCanvasPanelSlot* UTldmScreen::Place(UCanvasPanel* Canvas, UWidget* Child, float X, float Y, float Width, float Height)
{
	return AddToCanvas(Canvas, Child, FAnchors(0.f, 0.f), FMargin(Dp(X), Dp(Y), Dp(Width), Dp(Height)), FVector2D::ZeroVector, Width <= 0.f);
}

UCanvasPanel* UTldmScreen::MakeCanvas()
{
	return WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
}

void UTldmScreen::AddToOverlay(UOverlay* Overlay, UWidget* Child, EHorizontalAlignment HAlign, EVerticalAlignment VAlign, const FMargin& InPadding)
{
	UOverlaySlot* NewSlot = Overlay->AddChildToOverlay(Child);
	NewSlot->SetHorizontalAlignment(HAlign);
	NewSlot->SetVerticalAlignment(VAlign);
	NewSlot->SetPadding(InPadding);
}

// ---------------------------------------------------------------------------
// Page scaffolding
// ---------------------------------------------------------------------------

UVerticalBox* UTldmScreen::MakePageColumn(UCanvasPanel* Root, const FLinearColor& Background, bool bFullScreen)
{
	PageColor = Background;
	UBorder* BackgroundBox = MakeBox(Background, 0.f, FMargin(0.f));
	AddToCanvas(Root, BackgroundBox, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	if (bFullScreen)
	{
		UVerticalBox* Full = MakeVBox();
		AddToCanvas(Root, Full, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
		return Full;
	}

	// Safe zone keeps content clear of notches, punch-hole cameras and gesture bars.
	USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass());
	AddToCanvas(Root, Safe, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	UVerticalBox* Column = MakeVBox();
	Safe->AddChild(Column);
	return Column;
}

UWidget* UTldmScreen::MakeSafe(UWidget* Content, bool bTop, bool bBottom)
{
	USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass());
	Safe->SetSidesToPad(false, false, bTop, bBottom);
	Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Safe->AddChild(Content);
	return Safe;
}

UCanvasPanel* UTldmScreen::MakeScenery()
{
	UCanvasPanel* Canvas = MakeCanvas();
	Canvas->SetClipping(EWidgetClipping::ClipToBounds);
	return Canvas;
}

UVerticalBox* UTldmScreen::MakeScrollContent(UVerticalBox* Column, const FMargin& InPadding)
{
	UScrollBox* Scroll = MakeScrollBox();
	UOverlay* Area = MakeOverlay();
	AddToOverlay(Area, Scroll, HAlign_Fill, VAlign_Fill);
	AddV(Column, Area, FMargin(0.f), HAlign_Fill, true);

	if (UMaterialInterface* Material = TldmGlass::LoadMaterial(TEXT("M_TldmEdge")))
	{
		FTldmScrollEdges& Edges = ScrollEdges.AddDefaulted_GetRef();
		Edges.Scroll = Scroll;
		Edges.Page = PageColor;
		// The page as drawn so far, for the two strips. The navigation bar takes its own, later copy.
		UTldmBackdropCapture* Capture = WidgetTree->ConstructWidget<UTldmBackdropCapture>(UTldmBackdropCapture::StaticClass());
		Capture->SetVisibility(ESlateVisibility::Collapsed);
		AddToOverlay(Area, Capture, HAlign_Fill, VAlign_Fill);
		Edges.Capture = Capture;
		for (int32 i = 0; i < 2; ++i)
		{
			UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Material, this);
			UImage* Strip = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			FSlateBrush Brush; // carries the height: SetDesiredSizeOverride does nothing before the image is on screen
			Brush.SetResourceObject(Instance);
			Brush.ImageSize = FVector2D(1.f, ScrollEdgeHeight);
			Strip->SetBrush(Brush);
			Strip->SetVisibility(ESlateVisibility::Collapsed);
			AddToOverlay(Area, Strip, HAlign_Fill, i == 0 ? VAlign_Top : VAlign_Bottom);
			Edges.Strips[i] = Strip;
			Edges.Materials[i] = Instance;
		}
	}

	UVerticalBox* Content = MakeVBox();
	if (UScrollBoxSlot* NewSlot = Cast<UScrollBoxSlot>(Scroll->AddChild(Content)))
	{
		NewSlot->SetPadding(InPadding);
	}
	return Content;
}

UScrollBox* UTldmScreen::MakeScrollBox()
{
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	FScrollBoxStyle Style = Scroll->GetWidgetStyle();
	Style.SetTopShadowBrush(FSlateNoResource());
	Style.SetBottomShadowBrush(FSlateNoResource());
	Style.SetLeftShadowBrush(FSlateNoResource());
	Style.SetRightShadowBrush(FSlateNoResource());
	Scroll->SetWidgetStyle(Style);
	return Scroll;
}

void UTldmScreen::TickScrollEdges()
{
	const bool bBlur = TldmGlass::CanBend();
	for (const FTldmScrollEdges& Edges : ScrollEdges)
	{
		const UScrollBox* Scroll = Edges.Scroll.Get();
		if (!Scroll)
		{
			continue;
		}
		const float Offset = Scroll->GetScrollOffset();
		const float Hidden[2] = { Offset, Scroll->GetScrollOffsetOfEnd() - Offset }; // content past the top and the bottom
		bool bAny = false;
		for (int32 i = 0; i < 2; ++i)
		{
			UImage* Strip = Edges.Strips[i].Get();
			UMaterialInstanceDynamic* Material = Edges.Materials[i].Get();
			if (!Strip || !Material)
			{
				continue;
			}
			// The band is thin at the start of a scroll and grows with it, but it always hides the cut itself.
			const float Share = FMath::Clamp((Hidden[i] * 1.5f + 10.f) / ScrollEdgeHeight, 0.f, 1.f);
			const bool bShow = Hidden[i] > 0.5f;
			bAny |= bShow;
			Strip->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			if (bShow)
			{
				Strip->SetRenderOpacity(FMath::Clamp(Hidden[i] / 8.f, 0.f, 1.f));
				const float Scale = Scroll->GetCachedGeometry().GetAccumulatedLayoutTransform().GetScale();
				Material->SetVectorParameterValue(TEXT("Edge"), FLinearColor(i == 0 ? -1.f : 1.f, ScrollEdgeHeight, Scale, bBlur ? 1.f : 0.f));
				Material->SetVectorParameterValue(TEXT("Flat"), TldmGlass::ToDisplay(Edges.Page.CopyWithNewOpacity(Share)));
			}
		}
		if (UWidget* Capture = Edges.Capture.Get())
		{
			Capture->SetVisibility(bAny && bBlur ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}

UWidget* UTldmScreen::MakeTicks(int32 Done, int32 Total, const FLinearColor& Fill, const FLinearColor& Rest)
{
	UHorizontalBox* Row = MakeHBox();
	for (int32 i = 0; i < Total; ++i)
	{
		AddH(Row, MakeSizeBox(MakeBox(i < Done ? Fill : Rest, Dp(2.5f), FMargin(0.f)), 0.f, Dp(5.f)),
			FMargin(i > 0 ? Dp(4.f) : 0.f, 0.f, 0.f, 0.f), true);
	}
	return Row;
}

UWidget* UTldmScreen::MakeLine()
{
	return MakeSizeBox(MakeBox(TldmColors::Line(), 0.f, FMargin(0.f)), 0.f, Dp(1.5f));
}

UWidget* UTldmScreen::MakeSegmented(const TArray<FString>& Icons, const TArray<FString>& Labels, int32 Selected,
	TFunction<void(int32)> OnSelect)
{
	TSharedPtr<FTldmSegmented> Control = MakeShared<FTldmSegmented>();
	UHorizontalBox* Row = MakeHBox();
	for (int32 i = 0; i < Labels.Num(); ++i)
	{
		UHorizontalBox* Content = MakeHBox();
		UImage* Icon = MakeIcon(Icons.IsValidIndex(i) ? Icons[i] : FString(), Dp(24.f), FLinearColor::White); // coloured in TickSegmented
		if (Icon)
		{
			AddH(Content, Icon, FMargin(0.f, 0.f, Dp(8.f), 0.f));
		}
		UTextBlock* Label = MakeText(Labels[i], 16.f, TldmColors::Ink(), ETldmFont::TextBold, false);
		AddH(Content, Label);
		UOverlay* Cell = MakeOverlay();
		AddToOverlay(Cell, Content, HAlign_Center, VAlign_Center);
		AddH(Row, Cell, FMargin(0.f), true, VAlign_Fill);
		Control->Icons.Add(Icon);
		Control->Labels.Add(Label);
	}
	UWidget* Glass = MakePageGlass(Row, SegmentedRadius, TldmColors::Plate());
	AddLensTop(Glass);
	SetSpringFeel(Glass, 305.f, 21.f); // same small bounce as the navigation bar

	Control->Glass = Glass;
	Control->Lens.Count = Labels.Num();
	Control->Lens.Grow = 0.65f;
	Control->Lens.Select(Selected);
	Control->Selected = Control->Lens.Index;
	Control->OnSelect = MoveTemp(OnSelect);
	SegmentedControls.Add(Control);

	UTldmTouchPad* Pad = MakeTouchPad();
	TWeakObjectPtr<UTldmTouchPad> WeakPad(Pad);
	Pad->OnPad = [this, Control, WeakPad](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		UWidget* Bar = Control->Glass.Get();
		UTldmTouchPad* Touched = WeakPad.Get();
		if (!Bar || !Touched)
		{
			return;
		}
		// Measured on the screen, because the control itself moves along when the page scrolls.
		const FGeometry& Geometry = Touched->GetCachedGeometry();
		const float ScreenY = static_cast<float>(FVector2D(Geometry.LocalToAbsolute(Local)).Y)
			/ FMath::Max(static_cast<float>(Geometry.GetAccumulatedLayoutTransform().GetScale()), 0.01f);
		FVector2D Scale, Offset;
		TldmGlass::Lean(Local, Size, Scale, Offset);

		switch (Event)
		{
		case ETldmPadEvent::Pressed:
			Control->bScrolling = false;
			Control->PressY = ScreenY;
			for (UPanelWidget* Parent = Touched->GetParent(); Parent && !Control->Scroll.IsValid(); Parent = Parent->GetParent())
			{
				Control->Scroll = Cast<UScrollBox>(Parent);
			}
			Control->StartOffset = Control->Scroll.IsValid() ? Control->Scroll->GetScrollOffset() : 0.f;
			Control->Lens.Press(Local, Size);
			SetSpringTarget(Bar, Scale, Offset);
			break;

		case ETldmPadEvent::Moved:
		{
			const float Travel = ScreenY - Control->PressY;
			if (!Control->bScrolling && !Control->Lens.bDragging && Control->Scroll.IsValid() && FMath::Abs(Travel) > 14.f)
			{
				Control->bScrolling = true;
				Control->Lens.Cancel(Control->Selected);
				SetSpringTarget(Bar, FVector2D(1.f, 1.f));
			}
			if (Control->bScrolling)
			{
				if (UScrollBox* Scroll = Control->Scroll.Get())
				{
					Scroll->SetScrollOffset(FMath::Clamp(Control->StartOffset - Travel, 0.f, FMath::Max(Scroll->GetScrollOffsetOfEnd(), 0.f)));
				}
				break;
			}
			Control->Lens.Move(Local, Size);
			SetSpringTarget(Bar, Scale, Offset);
			break;
		}

		case ETldmPadEvent::Released:
			if (Control->bScrolling)
			{
				Control->bScrolling = false;
				break;
			}
			SetSpringTarget(Bar, FVector2D(1.f, 1.f));
			if (Control->Lens.Release(Local, Size) != Control->Selected)
			{
				Control->Selected = Control->Lens.Index;
				Control->bPending = true;
				Control->Waited = 0.f;
			}
			break;
		}
	};

	UOverlay* Stack = MakeOverlay();
	AddToOverlay(Stack, Glass, HAlign_Fill, VAlign_Fill);
	AddToOverlay(Stack, Pad, HAlign_Fill, VAlign_Fill);
	return MakeSizeBox(Stack, 0.f, SegmentedHeight);
}

UWidget* UTldmScreen::MakeSlider(const FString& Title, float Value, TFunction<void(float, bool)> OnChange)
{
	constexpr float ThumbSize = Dp(36.f);
	constexpr float TrackHeight = Dp(10.f);

	UTextBlock* Percent = MakeText(FString(), 16.f, TldmColors::Mute(), ETldmFont::Text, false, ETextJustify::Right);
	UHorizontalBox* Head = MakeHBox();
	AddH(Head, MakeText(Title, 17.f, TldmColors::Ink(), ETldmFont::TextBold, false), FMargin(0.f), true);
	AddH(Head, Percent);

	// The filled part and the rest share the width left over by the thumb, so no size has to be measured.
	UWidget* Thumb = MakeOutlineBox(TldmColors::IsDark() ? TldmColors::White() : TldmColors::Plate(), TldmColors::Strong(), 999.f, FMargin(0.f), nullptr, Dp(3.f));
	// Fill and thumb have a row each, so the thumb is always drawn on top. Both rows split the width in the same place.
	UHorizontalBox* FillRow = MakeHBox();
	UHorizontalBoxSlot* FillBefore = AddH(FillRow, MakeSizeBox(MakeBox(TldmColors::Strong(), TrackHeight * 0.5f, FMargin(0.f)), 0.f, TrackHeight),
		FMargin(0.f, 0.f, -ThumbSize * 0.5f, 0.f), true); // runs on under the thumb
	AddH(FillRow, MakeSpacer(ThumbSize, 1.f));
	UHorizontalBoxSlot* FillAfter = AddH(FillRow, MakeSpacer(0.f, 1.f), FMargin(0.f), true);
	UHorizontalBox* Row = MakeHBox();
	UHorizontalBoxSlot* Before = AddH(Row, MakeSpacer(0.f, 1.f), FMargin(0.f), true);
	UOverlay* Knob = MakeOverlay();
	TSharedPtr<FTldmSliderKnob> Liquid;
	if (TldmGlass::CanBend())
	{
		Liquid = SliderKnobs.Add_GetRef(MakeShared<FTldmSliderKnob>());
		UWidget* Drop = BuildGlass(nullptr, 999.f, FMargin(0.f), ETldmGlassKind::Control, TldmColors::IsDark(), TldmColors::Clear());
		Drop->SetVisibility(ESlateVisibility::Collapsed);
		FTldmGlassPiece* Piece = FindGlass(Drop);
		Piece->bFreeShape = true;
		Piece->LensPart = ETldmLensPart::Lens;
		Piece->LensZoom = 0.2f;
		AddToOverlay(Knob, Drop, HAlign_Fill, VAlign_Fill);
		UTldmBackdropCapture* Capture = WidgetTree->ConstructWidget<UTldmBackdropCapture>(UTldmBackdropCapture::StaticClass());
		Capture->SetVisibility(ESlateVisibility::Collapsed);
		Liquid->Solid = Thumb;
		Liquid->Glass = Drop;
		Liquid->Capture = Capture;
	}
	AddToOverlay(Knob, Thumb, HAlign_Fill, VAlign_Fill); // above the glass, so it can fade without leaving a hole
	AddH(Row, MakeSizeBox(Knob, ThumbSize, ThumbSize));
	UHorizontalBoxSlot* After = AddH(Row, MakeSpacer(0.f, 1.f), FMargin(0.f), true);

	struct FSlide
	{
		TWeakObjectPtr<UScrollBox> Scroll;
		FVector2D Press = FVector2D::ZeroVector;
		float StartOffset = 0.f;
		bool bDragging = false;
		bool bScrolling = false;
	};
	TSharedRef<FSlide> Slide = MakeShared<FSlide>();
	TWeakObjectPtr<UTextBlock> WeakPercent(Percent);
	const TArray<TWeakObjectPtr<UHorizontalBoxSlot>> WeakBefore = { Before, FillBefore };
	const TArray<TWeakObjectPtr<UHorizontalBoxSlot>> WeakAfter = { After, FillAfter };
	auto Lift = [this, Liquid, WeakThumb = TWeakObjectPtr<UWidget>(Thumb)](bool bUp)
	{
		if (Liquid)
		{
			Liquid->Lift.Target = bUp ? 1.f : 0.f;
		}
		else if (WeakThumb.IsValid())
		{
			SetSpringTarget(WeakThumb.Get(), bUp ? FVector2D(1.18f, 1.18f) : FVector2D(1.f, 1.f));
		}
	};
	auto Show = [WeakPercent, WeakBefore, WeakAfter](float NewValue)
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = NewValue;
		for (const TWeakObjectPtr<UHorizontalBoxSlot>& Each : WeakBefore) { if (Each.IsValid()) { Each->SetSize(Size); } }
		Size.Value = 1.f - NewValue;
		for (const TWeakObjectPtr<UHorizontalBoxSlot>& Each : WeakAfter) { if (Each.IsValid()) { Each->SetSize(Size); } }
		if (WeakPercent.IsValid()) { WeakPercent->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(NewValue * 100.f)))); }
	};
	Show(FMath::Clamp(Value, 0.f, 1.f));

	UTldmTouchPad* Pad = MakeTouchPad();
	TWeakObjectPtr<UTldmTouchPad> WeakPad(Pad);
	Pad->OnPad = [Slide, Show, Lift, WeakPad, OnChange = MoveTemp(OnChange)](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
	{
		UTldmTouchPad* Touched = WeakPad.Get();
		if (!Touched)
		{
			return;
		}
		// Measured on the screen, because the slider itself moves along when the page scrolls.
		const FGeometry& Geometry = Touched->GetCachedGeometry();
		const FVector2D Screen = FVector2D(Geometry.LocalToAbsolute(Local))
			/ FMath::Max(static_cast<float>(Geometry.GetAccumulatedLayoutTransform().GetScale()), 0.01f);
		const FVector2D Travel = Screen - Slide->Press;
		// Whole percents, so the number shown is the number saved.
		const float Raw = static_cast<float>((Local.X - ThumbSize * 0.5f) / FMath::Max(Size.X - ThumbSize, 1.0));
		const float NewValue = FMath::RoundToFloat(FMath::Clamp(Raw, 0.f, 1.f) * 100.f) / 100.f;

		switch (Event)
		{
		case ETldmPadEvent::Pressed:
			Slide->Press = Screen;
			Slide->bDragging = false;
			Slide->bScrolling = false;
			for (UPanelWidget* Parent = Touched->GetParent(); Parent && !Slide->Scroll.IsValid(); Parent = Parent->GetParent())
			{
				Slide->Scroll = Cast<UScrollBox>(Parent);
			}
			Slide->StartOffset = Slide->Scroll.IsValid() ? Slide->Scroll->GetScrollOffset() : 0.f;
			Lift(true);
			break;

		case ETldmPadEvent::Moved:
			if (!Slide->bDragging && !Slide->bScrolling)
			{
				// The first clear direction decides: sideways moves the slider, up or down scrolls the page.
				if (FMath::Abs(Travel.X) > 10.f && FMath::Abs(Travel.X) >= FMath::Abs(Travel.Y))
				{
					Slide->bDragging = true;
				}
				else if (FMath::Abs(Travel.Y) > 14.f)
				{
					Slide->bScrolling = true;
					Lift(false);
				}
			}
			if (Slide->bDragging)
			{
				Show(NewValue);
				if (OnChange) { OnChange(NewValue, false); }
			}
			else if (UScrollBox* Scroll = Slide->bScrolling ? Slide->Scroll.Get() : nullptr)
			{
				Scroll->SetScrollOffset(FMath::Clamp(Slide->StartOffset - static_cast<float>(Travel.Y), 0.f, FMath::Max(Scroll->GetScrollOffsetOfEnd(), 0.f)));
			}
			break;

		case ETldmPadEvent::Released:
			Lift(false);
			if (!Slide->bScrolling)
			{
				Show(NewValue);
				if (OnChange) { OnChange(NewValue, true); }
			}
			break;
		}
	};

	UOverlay* Stack = MakeOverlay();
	AddToOverlay(Stack, MakeSizeBox(MakeBox(TldmColors::Line(), TrackHeight * 0.5f, FMargin(0.f)), 0.f, TrackHeight), HAlign_Fill, VAlign_Center);
	AddToOverlay(Stack, FillRow, HAlign_Fill, VAlign_Center);
	if (Liquid)
	{
		AddToOverlay(Stack, Liquid->Capture.Get(), HAlign_Fill, VAlign_Fill, FMargin(-Dp(20.f), -Dp(8.f))); // the glass reaches past the ends of the track
	}
	AddToOverlay(Stack, Row, HAlign_Fill, VAlign_Center);
	AddToOverlay(Stack, Pad, HAlign_Fill, VAlign_Fill);

	UVerticalBox* Box = MakeVBox();
	AddV(Box, Head);
	AddV(Box, MakeSizeBox(Stack, 0.f, Dp(48.f)));
	return Box;
}

UWidget* UTldmScreen::MakeSwitchRow(const FString& Title, bool bOn, TFunction<void(bool)> OnChange)
{
	constexpr float Travel = Dp(24.f);
	UBorder* Track = MakeBox(FLinearColor::White, Dp(18.f), FMargin(0.f));
	UWidget* Thumb = MakeSizeBox(MakeBox(TldmColors::White(), Dp(14.f), FMargin(0.f)), Dp(28.f), Dp(28.f));
	Track->SetBrushColor(bOn ? TldmColors::Strong() : TldmColors::Line());
	SetSpringFeel(Thumb, 420.f, 26.f);
	SnapSpring(Thumb, FVector2D(1.f, 1.f), FVector2D(bOn ? Travel : 0.f, 0.f));
	UOverlay* Switch = MakeOverlay();
	AddToOverlay(Switch, Track, HAlign_Fill, VAlign_Fill);
	AddToOverlay(Switch, Thumb, HAlign_Left, VAlign_Center, FMargin(Dp(4.f), 0.f, 0.f, 0.f));

	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeText(Title, 16.5f, TldmColors::Ink(), ETldmFont::TextBold), FMargin(0.f, 0.f, Dp(16.f), 0.f), true);
	AddH(Row, MakeSizeBox(Switch, Dp(60.f), Dp(36.f)));

	TSharedRef<bool> bState = MakeShared<bool>(bOn);
	TWeakObjectPtr<UBorder> WeakTrack(Track);
	TWeakObjectPtr<UWidget> WeakThumb(Thumb);
	return MakeSizeBox(MakeButton(Row, TldmColors::Clear(), Dp(14.f), FMargin(0.f),
		[this, bState, WeakTrack, WeakThumb, OnChange = MoveTemp(OnChange)]()
		{
			*bState = !*bState;
			if (WeakTrack.IsValid()) { WeakTrack->SetBrushColor(*bState ? TldmColors::Strong() : TldmColors::Line()); }
			if (WeakThumb.IsValid()) { SetSpringTarget(WeakThumb.Get(), FVector2D(1.f, 1.f), FVector2D(*bState ? Travel : 0.f, 0.f)); }
			if (OnChange) { OnChange(*bState); }
		}), 0.f, Dp(60.f));
}

void UTldmScreen::TickSliders(float DeltaTime)
{
	SliderKnobs.RemoveAll([](const TSharedRef<FTldmSliderKnob>& Knob) { return !Knob->Solid.IsValid() || !Knob->Glass.IsValid() || !Knob->Capture.IsValid(); });
	for (const TSharedRef<FTldmSliderKnob>& Knob : SliderKnobs)
	{
		FTldmGlassSpring& Spring = Knob->Lift;
		if (Spring.Target <= 0.f && Spring.Value < 0.01f && FMath::Abs(Spring.Velocity) < 0.1f)
		{
			Spring.Snap(0.f);
		}
		Spring.Step(0.30f, 0.62f, DeltaTime); // swings a little past its size, like the other glass
		const float Clear = FMath::Clamp(Spring.Value * 1.6f, 0.f, 1.f);
		const bool bGlass = Clear > 0.01f;
		Knob->Copies = bGlass ? Knob->Copies + 1 : 0;
		const bool bReady = Knob->Copies > CopyFrames;
		Knob->Capture->SetVisibility(bGlass ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Knob->Glass->SetVisibility(bGlass ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Knob->Glass->SetRenderOpacity(bReady ? 1.f : 0.f);
		Knob->Solid->SetRenderOpacity(bReady ? 1.f - Clear : 1.f);
		if (FTldmGlassPiece* Piece = FindGlass(Knob->Glass.Get()))
		{
			// From the disc at rest to a wide drop, large enough to show the track bending at its rim.
			const FVector4 Rect(0.0, 0.0, FMath::Lerp(Dp(18.f), Dp(27.f), Spring.Value), FMath::Lerp(Dp(18.f), Dp(20.f), Spring.Value));
			Piece->Shape = Rect;
			Piece->Lens = Rect;
			Piece->LensLift = Clear;
		}
	}
}

void UTldmScreen::TickSegmented(float DeltaTime)
{
	SegmentedControls.RemoveAll([](const TSharedPtr<FTldmSegmented>& Control) { return !Control->Glass.IsValid(); });
	for (int32 i = 0; i < SegmentedControls.Num(); ++i) // by index: OnSelect may rebuild parts of the page
	{
		const TSharedPtr<FTldmSegmented> Control = SegmentedControls[i];
		FTldmGlassLens& Lens = Control->Lens;
		Lens.SetWidth(static_cast<float>(Control->Glass->GetCachedGeometry().GetLocalSize().X));
		Lens.Tick(DeltaTime);
		if (FTldmGlassPiece* Piece = FindGlass(Control->Glass.Get()))
		{
			Piece->Lens = Lens.GetRect(SegmentedHeight, SegmentedInset, SegmentedInset);
			Piece->LensCorner = SegmentedRadius - SegmentedInset;
			Piece->LensLift = Lens.Lift.Value;
			Piece->LensTint = TldmColors::Strong(); // alpha 1: paint, not tinted glass
			Piece->Glow = Lens.Glow;
			Piece->Touch = Lens.Touch;
		}
		// The lifted lens is clear, so its label goes back to the colour of the others for as long.
		const FLinearColor Chosen = FMath::Lerp(TldmColors::OnStrong(), TldmColors::Ink(), FMath::Clamp(Lens.Lift.Value, 0.f, 1.f));
		for (int32 k = 0; k < Control->Labels.Num(); ++k)
		{
			const FLinearColor Color = k == Lens.Index ? Chosen : TldmColors::Ink();
			if (Control->Labels[k].IsValid()) { Control->Labels[k]->SetColorAndOpacity(FSlateColor(Color)); }
			if (Control->Icons[k].IsValid()) { Control->Icons[k]->SetColorAndOpacity(Color); }
		}
		if (Control->bPending)
		{
			// Let the lens arrive first. The new theme, for example, redraws the whole page.
			Control->Waited += DeltaTime;
			if (Control->Waited > 0.4f || FMath::Abs(Lens.X.Target - Lens.X.Value) < 6.f)
			{
				Control->bPending = false;
				if (Control->OnSelect)
				{
					Control->OnSelect(Control->Selected);
				}
			}
		}
	}
}
