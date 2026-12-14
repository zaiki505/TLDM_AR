#include "UI/TldmGestureLayer.h"
#include "Core/TldmPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "HAL/PlatformTime.h"

namespace
{
	constexpr double TapMaxSeconds = 0.35;
	constexpr float TapSlopFraction = 0.035f; // of widget width
	constexpr int32 MousePointer = 1000;      // keeps mouse separate from touch indices
}

TSharedRef<SWidget> UTldmGestureLayer::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		UBorder* HitArea = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HitArea"));
		HitArea->SetBrush(FSlateColorBrush(FLinearColor(0.f, 0.f, 0.f, 0.f)));
		HitArea->SetVisibility(ESlateVisibility::Visible);
		WidgetTree->RootWidget = HitArea;
	}
	SetVisibility(ESlateVisibility::Visible);
	return Super::RebuildWidget();
}

FVector2D UTldmGestureLayer::ToViewportPixels(const FGeometry& Geometry, const FVector2D& Local) const
{
	const FVector2D LocalSize(Geometry.GetLocalSize());
	int32 SizeX = 0;
	int32 SizeY = 0;
	if (Controller)
	{
		Controller->GetViewportSize(SizeX, SizeY);
	}
	if (LocalSize.X <= 0.0 || LocalSize.Y <= 0.0 || SizeX <= 0 || SizeY <= 0)
	{
		return Local;
	}
	return FVector2D(Local.X / LocalSize.X * SizeX, Local.Y / LocalSize.Y * SizeY);
}

void UTldmGestureLayer::GetTwoFinger(float& OutDistance, float& OutAngle, FVector2D& OutMidpoint) const
{
	TArray<FVector2D> Points;
	Pointers.GenerateValueArray(Points);
	if (Points.Num() < 2)
	{
		OutDistance = 1.f;
		OutAngle = 0.f;
		OutMidpoint = FVector2D::ZeroVector;
		return;
	}
	OutMidpoint = (Points[0] + Points[1]) * 0.5f;
	const FVector2D Delta = Points[1] - Points[0];
	OutDistance = FMath::Max(1.f, static_cast<float>(Delta.Size()));
	OutAngle = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
}

FReply UTldmGestureLayer::PointerDown(int32 Pointer, const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2D Local(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()));
	Pointers.Add(Pointer, Local);

	if (Pointers.Num() == 1)
	{
		PressLocal = Local;
		LastLocal = Local;
		PressTime = FPlatformTime::Seconds();
		bTapCandidate = true;
		bHadTwoFingers = false;
	}
	else if (Pointers.Num() == 2)
	{
		bTapCandidate = false;
		bHadTwoFingers = true;
		GetTwoFinger(PinchStartDistance, PinchStartAngle, PinchStartMidpoint);
		if (Controller)
		{
			Controller->OnGesturePinchStart();
		}
	}

	const TSharedPtr<SWidget> Cached = GetCachedWidget();
	return Cached.IsValid() ? FReply::Handled().CaptureMouse(Cached.ToSharedRef()) : FReply::Handled();
}

FReply UTldmGestureLayer::PointerMove(int32 Pointer, const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!Pointers.Contains(Pointer))
	{
		return FReply::Unhandled();
	}
	const FVector2D Local(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()));
	Pointers[Pointer] = Local;

	if (Pointers.Num() >= 2)
	{
		float Distance = 1.f;
		float Angle = 0.f;
		FVector2D Midpoint;
		GetTwoFinger(Distance, Angle, Midpoint);
		// Screen Y grows downwards, so moving both fingers up gives a positive lift.
		const float Height = FMath::Max(1.f, static_cast<float>(Geometry.GetLocalSize().Y));
		const float Lift = static_cast<float>(PinchStartMidpoint.Y - Midpoint.Y) / Height;
		if (Controller)
		{
			Controller->OnGesturePinch(Distance / PinchStartDistance, FMath::FindDeltaAngleDegrees(PinchStartAngle, Angle), Lift);
		}
		return FReply::Handled();
	}

	// One finger. After a pinch, the leftover finger is ignored until everything lifts.
	if (!bHadTwoFingers)
	{
		const float Width = FMath::Max(1.f, static_cast<float>(Geometry.GetLocalSize().X));
		if (FVector2D::Distance(Local, PressLocal) > Width * TapSlopFraction)
		{
			bTapCandidate = false;
		}
		if (!bTapCandidate && Controller)
		{
			// Both axes as a fraction of the width, so a sideways and an upward swipe turn the model equally.
			Controller->OnGestureDrag(static_cast<float>(Local.X - LastLocal.X) / Width, static_cast<float>(Local.Y - LastLocal.Y) / Width);
		}
	}
	LastLocal = Local;
	return FReply::Handled();
}

FReply UTldmGestureLayer::PointerUp(int32 Pointer, const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!Pointers.Contains(Pointer))
	{
		return FReply::Unhandled();
	}
	Pointers.Remove(Pointer);

	if (Pointers.Num() == 0)
	{
		const bool bQuick = (FPlatformTime::Seconds() - PressTime) < TapMaxSeconds;
		if (bTapCandidate && bQuick && !bHadTwoFingers && Controller)
		{
			Controller->OnGestureTap(ToViewportPixels(Geometry, PressLocal));
		}
		bTapCandidate = false;
		bHadTwoFingers = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Handled();
}

FReply UTldmGestureLayer::NativeOnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) { return PointerDown(Event.GetPointerIndex(), Geometry, Event); }
FReply UTldmGestureLayer::NativeOnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) { return PointerMove(Event.GetPointerIndex(), Geometry, Event); }
FReply UTldmGestureLayer::NativeOnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) { return PointerUp(Event.GetPointerIndex(), Geometry, Event); }
FReply UTldmGestureLayer::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) { return PointerDown(MousePointer, Geometry, Event); }
FReply UTldmGestureLayer::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) { return PointerMove(MousePointer, Geometry, Event); }
FReply UTldmGestureLayer::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) { return PointerUp(MousePointer, Geometry, Event); }

FReply UTldmGestureLayer::NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Controller)
	{
		Controller->OnGestureWheel(Event.GetWheelDelta());
	}
	return FReply::Handled();
}
