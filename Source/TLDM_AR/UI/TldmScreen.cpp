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
#include "Framework/Application/SlateUser.h"
#include "Styling/SlateTypes.h"
#include "Blueprint/WidgetLayoutLibrary.h"

namespace
{
	/** Radius at or above this means "pill": fully rounded ends whatever the widget's height. */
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
	constexpr float SegmentedHeight = 80.f;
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
	TickSegmented(InDeltaTime); // before the glass, which sends the lens to the material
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

UWidget* UTldmScreen::MakeLiquid(UWidget* Visual, UButton* ClickTarget)
{
	UOverlay* Stack = MakeOverlay();
	AddToOverlay(Stack, Visual, HAlign_Fill, VAlign_Fill);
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
	if (!TldmGlass::ShouldBend())
	{
		if (Kind == ETldmGlassKind::Inset || Tint.A > 0.f)
		{
			// A plain fill. The neutral one matches the round buttons the app shipped with.
			const FLinearColor Neutral = bDarkTone ? TldmColors::White(0.14f) : TldmColors::GlassPill();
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
	Piece.Root = Layers;
	Piece.Image = Image;
	Piece.Material = Material;
	Piece.Radius = Radius >= PillRadius ? -1.f : Radius;
	Piece.bDark = bDarkTone;
	Piece.Kind = Kind;
	Piece.Tint = Tint;
	return Layers;
}

FLinearColor UTldmScreen::BrassGlass()
{
	return TldmColors::Brass().CopyWithNewOpacity(0.85f);
}

UWidget* UTldmScreen::MakePageGlass(UWidget* Content, float Radius, const FLinearColor& Page, const FLinearColor& Tint)
{
	if (!TldmGlass::LoadMaterial())
	{
		return MakeOutlineBox(Tint.A > 0.f ? Tint.CopyWithNewOpacity(1.f) : TldmColors::Paper(), TldmColors::Line(), Radius, FMargin(0.f), Content);
	}
	// Coloured glass carries white words, so it is always the dark kind.
	UWidget* Root = BuildGlass(Content, Radius, FMargin(0.f), ETldmGlassKind::Control, TldmColors::IsDark() || Tint.A > 0.f, Tint);
	FindGlass(Root)->Page = Page.CopyWithNewOpacity(1.f);
	return Root;
}

UWidget* UTldmScreen::MakeGlassButton(UButton* Button, float Radius, const FLinearColor& Page, const FLinearColor& Tint)
{
	UWidget* Root = MakePageGlass(Button, Radius, Page, Tint);
	for (FTldmElastic& Entry : Elastics)
	{
		if (Entry.Button.Get() == Button)
		{
			Entry.Visual = Root; // the glass moves, and the button inside it moves along
		}
	}
	return Root;
}

UTldmBackdropCapture* UTldmScreen::AddBackdropCapture(UCanvasPanel* Root)
{
	UTldmBackdropCapture* Capture = WidgetTree->ConstructWidget<UTldmBackdropCapture>(UTldmBackdropCapture::StaticClass());
	Capture->SetVisibility(TldmGlass::ShouldBend() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	AddToCanvas(Root, Capture, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	return Capture;
}

FTldmGlassPiece* UTldmScreen::FindGlass(const UWidget* Root)
{
	return Root ? GlassPieces.FindByPredicate([Root](const FTldmGlassPiece& Piece) { return Piece.Root.Get() == Root; }) : nullptr;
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

void UTldmScreen::TickGlass(float DeltaTime)
{
	GlassPieces.RemoveAll([](const FTldmGlassPiece& Piece) { return !Piece.Root.IsValid() || !Piece.Image.IsValid(); });
	for (FTldmGlassPiece& Piece : GlassPieces)
	{
		Piece.Glow.Step(Piece.Glow.Target > 0.f ? 0.1f : 0.5f, 1.f, DeltaTime);
		Piece.PushToMaterial();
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

UTextBlock* UTldmScreen::MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold, bool bWrap, ETextJustify::Type Justify)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = Size;
	Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(Justify);
	Block->SetAutoWrapText(bWrap);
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

UBorder* UTldmScreen::MakeOutlineBox(const FLinearColor& Background, const FLinearColor& Outline, float Radius, const FMargin& InPadding, UWidget* Content)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush Brush = FSlateRoundedBoxBrush(Background, Radius >= PillRadius ? 0.f : Radius, Outline, 2.f);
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

UButton* UTldmScreen::MakeTextButton(const FString& Label, int32 Size, const FLinearColor& Background, const FLinearColor& Foreground,
	const FMargin& InPadding, float Radius, TFunction<void()> OnClick)
{
	UTextBlock* Text = MakeText(Label, Size, Foreground, true, false, ETextJustify::Center);
	return MakeButton(Text, Background, Radius, InPadding, MoveTemp(OnClick));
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

UButton* UTldmScreen::MakeIconButton(const FString& Icon, const FString& Label, int32 FontSize, float IconSize,
	const FLinearColor& Background, const FLinearColor& Foreground, const FMargin& InPadding, float Radius,
	TFunction<void()> OnClick, bool bStacked)
{
	UImage* IconImage = MakeIcon(Icon, IconSize, Foreground);
	UTextBlock* Text = Label.IsEmpty() ? nullptr : MakeText(Label, FontSize, Foreground, true, false, ETextJustify::Center);

	UWidget* Content = nullptr;
	if (bStacked)
	{
		UVerticalBox* Box = MakeVBox();
		if (IconImage) { AddV(Box, IconImage, FMargin(0.f), HAlign_Center); }
		if (Text) { AddV(Box, Text, FMargin(0.f, IconImage ? 6.f : 0.f, 0.f, 0.f), HAlign_Center); }
		Content = Box;
	}
	else
	{
		UHorizontalBox* Box = MakeHBox();
		if (IconImage) { AddH(Box, IconImage); }
		if (Text) { AddH(Box, Text, FMargin(IconImage ? 12.f : 0.f, 0.f, 0.f, 0.f)); }
		Content = Box;
	}

	UButton* Button = MakeButton(Content, Background, Radius, InPadding, MoveTemp(OnClick));
	if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Content->Slot))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Center);
	}
	return Button;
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

UVerticalBox* UTldmScreen::MakePageColumn(UCanvasPanel* Root, const FLinearColor& Background)
{
	PageColor = Background;
	UBorder* BackgroundBox = MakeBox(Background, 0.f, FMargin(0.f));
	AddToCanvas(Root, BackgroundBox, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	// Safe zone keeps content clear of notches, punch-hole cameras and gesture bars.
	USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass());
	AddToCanvas(Root, Safe, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	UVerticalBox* Column = MakeVBox();
	Safe->AddChild(Column);
	return Column;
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
	const bool bBlur = TldmGlass::ShouldBend();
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

UImage* UTldmScreen::MakeCardPicture(UTexture* Picture, float InCardHeight, float PictureSize, float MiddleY, float Radius)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FSlateBrush Brush;
	Brush.SetResourceObject(Picture);
	if (UMaterialInterface* Material = TldmGlass::LoadMaterial(TEXT("M_TldmCardPicture")))
	{
		UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Material, this);
		Instance->SetTextureParameterValue(TEXT("Picture"), Picture);
		Instance->SetVectorParameterValue(TEXT("Place"),
			FLinearColor(PictureSize / InCardHeight, MiddleY / InCardHeight, Radius / InCardHeight, 0.f));
		Brush.SetResourceObject(Instance);
	}
	Brush.ImageSize = FVector2D(1.f, 1.f); // the card decides the size
	Image->SetBrush(Brush);
	return Image;
}

UWidget* UTldmScreen::MakeChip(const FString& Label, const FLinearColor& Background, const FLinearColor& Foreground, int32 Size)
{
	return MakeBox(Background, 999.f, FMargin(18.f, 8.f), MakeText(Label, Size, Foreground, true, false));
}

UWidget* UTldmScreen::MakeIconChip(const FString& Icon, const FString& Label, const FLinearColor& Background, const FLinearColor& Foreground, int32 Size)
{
	UHorizontalBox* Row = MakeHBox();
	if (UImage* IconImage = MakeIcon(Icon, Size * 1.3f, Foreground))
	{
		AddH(Row, IconImage, FMargin(0.f, 0.f, 8.f, 0.f));
	}
	AddH(Row, MakeText(Label, Size, Foreground, true, false));
	return MakeBox(Background, 999.f, FMargin(16.f, 8.f, 20.f, 8.f), Row);
}

UWidget* UTldmScreen::MakeIconBadge(const FString& Icon, float IconSize, float BoxSize, float Radius, const FLinearColor& Background, const FLinearColor& Foreground)
{
	// The icon fills its box: the alignment is set after the content, which is too late for the border's slot.
	// The whole app is drawn around these larger icons, so leave the order as it is.
	UBorder* Box = MakeBox(Background, Radius, FMargin(0.f), MakeIcon(Icon, IconSize, Foreground));
	Box->SetHorizontalAlignment(HAlign_Center);
	Box->SetVerticalAlignment(VAlign_Center);
	return MakeSizeBox(Box, BoxSize, BoxSize);
}

UWidget* UTldmScreen::MakeSectionHeader(const FString& Overline, const FString& Title, const FString& ActionLabel, TFunction<void()> OnAction)
{
	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(Overline.ToUpper(), 17, TldmColors::BrassDark(), true, false));
	AddV(Text, MakeText(Title, 32, TldmColors::Heading(), true), FMargin(0.f, 4.f, 0.f, 0.f));

	UHorizontalBox* Row = MakeHBox();
	AddH(Row, Text, FMargin(0.f), true, VAlign_Bottom);
	if (!ActionLabel.IsEmpty() && OnAction)
	{
		UHorizontalBox* Link = MakeHBox();
		AddH(Link, MakeText(ActionLabel, 21, TldmColors::BrassDark(), true, false));
		if (UImage* Arrow = MakeIcon(TEXT("arrow"), 26.f, TldmColors::BrassDark()))
		{
			AddH(Link, Arrow, FMargin(6.f, 0.f, 0.f, 0.f));
		}
		AddH(Row, MakeButton(Link, TldmColors::Clear(), 999.f, FMargin(12.f, 8.f), MoveTemp(OnAction)), FMargin(0.f), false, VAlign_Bottom);
	}
	return Row;
}

UWidget* UTldmScreen::MakeInfoRow(const FString& Icon, const FString& Title, const FString& Body)
{
	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeIconBadge(Icon, 34.f, 64.f, 20.f, TldmColors::BrassTint(), TldmColors::BrassDark()), FMargin(0.f), false, VAlign_Top);
	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(Title, 25, TldmColors::Heading(), true));
	AddV(Text, MakeText(Body, 22, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 0.f));
	AddH(Row, Text, FMargin(22.f, 0.f, 0.f, 0.f), true, VAlign_Top);
	return Row;
}

UWidget* UTldmScreen::MakeSegmented(const TArray<FString>& Icons, const TArray<FString>& Labels, int32 Selected, const FLinearColor& Page,
	TFunction<void(int32)> OnSelect)
{
	UHorizontalBox* Row = MakeHBox();
	for (int32 i = 0; i < Labels.Num(); ++i)
	{
		UHorizontalBox* Content = MakeHBox();
		if (UImage* Icon = MakeIcon(Icons.IsValidIndex(i) ? Icons[i] : FString(), 30.f, TldmColors::Heading()))
		{
			AddH(Content, Icon, FMargin(0.f, 0.f, 12.f, 0.f));
		}
		AddH(Content, MakeText(Labels[i], 21, TldmColors::Heading(), true, false));
		UOverlay* Cell = MakeOverlay();
		AddToOverlay(Cell, Content, HAlign_Center, VAlign_Center);
		AddH(Row, Cell, FMargin(0.f), true, VAlign_Fill);
	}
	UWidget* Glass = MakePageGlass(Row, 999.f, Page);
	SetSpringFeel(Glass, 305.f, 21.f); // same small bounce as the navigation bar

	TSharedPtr<FTldmSegmented> Control = MakeShared<FTldmSegmented>();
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

UWidget* UTldmScreen::MakeSlider(const FString& Title, const FString& Body, float Value, const FLinearColor& Page,
	TFunction<void(float, bool)> OnChange)
{
	constexpr float ThumbSize = 48.f;
	constexpr float TrackHeight = 14.f;
	constexpr float TouchHeight = 84.f;

	UTextBlock* Percent = MakeText(FString(), 21, TldmColors::BrassDark(), true, false, ETextJustify::Right);
	UHorizontalBox* Head = MakeHBox();
	AddH(Head, MakeText(Title, 21, TldmColors::Heading(), true, false), FMargin(0.f), true);
	AddH(Head, Percent);

	// The brass part and the rest share the width left over by the thumb, so no size has to be measured.
	UWidget* Thumb = MakePageGlass(MakeSpacer(1.f, 1.f), 999.f, Page, BrassGlass());
	UHorizontalBox* Row = MakeHBox();
	UHorizontalBoxSlot* Before = AddH(Row, MakeSizeBox(MakeBox(TldmColors::Brass(), TrackHeight * 0.5f, FMargin(0.f)), 0.f, TrackHeight), FMargin(0.f), true);
	AddH(Row, MakeSizeBox(Thumb, ThumbSize, ThumbSize));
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
	TWeakObjectPtr<UHorizontalBoxSlot> WeakBefore(Before);
	TWeakObjectPtr<UHorizontalBoxSlot> WeakAfter(After);
	TWeakObjectPtr<UWidget> WeakThumb(Thumb);
	auto Show = [WeakPercent, WeakBefore, WeakAfter](float NewValue)
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		if (WeakBefore.IsValid()) { Size.Value = NewValue; WeakBefore->SetSize(Size); }
		if (WeakAfter.IsValid()) { Size.Value = 1.f - NewValue; WeakAfter->SetSize(Size); }
		if (WeakPercent.IsValid()) { WeakPercent->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(NewValue * 100.f)))); }
	};
	Show(FMath::Clamp(Value, 0.f, 1.f));

	UTldmTouchPad* Pad = MakeTouchPad();
	TWeakObjectPtr<UTldmTouchPad> WeakPad(Pad);
	Pad->OnPad = [this, Slide, Show, WeakPad, WeakThumb, OnChange = MoveTemp(OnChange)](ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size)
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
			if (WeakThumb.IsValid()) { SetSpringTarget(WeakThumb.Get(), FVector2D(1.18f, 1.18f)); }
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
					if (WeakThumb.IsValid()) { SetSpringTarget(WeakThumb.Get(), FVector2D(1.f, 1.f)); }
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
			if (WeakThumb.IsValid()) { SetSpringTarget(WeakThumb.Get(), FVector2D(1.f, 1.f)); }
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
	AddToOverlay(Stack, Row, HAlign_Fill, VAlign_Center);
	AddToOverlay(Stack, Pad, HAlign_Fill, VAlign_Fill);

	UVerticalBox* Box = MakeVBox();
	AddV(Box, Head);
	AddV(Box, MakeText(Body, 19, TldmColors::Muted()), FMargin(0.f, 2.f, 0.f, 0.f));
	AddV(Box, MakeSizeBox(Stack, 0.f, TouchHeight));
	return Box;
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
			Piece->Lens = Lens.GetRect(SegmentedHeight, 6.f, 6.f);
			Piece->LensLift = Lens.Lift.Value;
			Piece->LensTint = BrassGlass();
			Piece->Glow = Lens.Glow;
			Piece->Touch = Lens.Touch;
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
