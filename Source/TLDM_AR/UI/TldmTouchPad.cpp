#include "UI/TldmTouchPad.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"

TSharedRef<SWidget> UTldmTouchPad::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		// A fully transparent border that still accepts hits.
		UBorder* HitArea = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HitArea"));
		HitArea->SetBrush(FSlateColorBrush(FLinearColor(0.f, 0.f, 0.f, 0.f)));
		HitArea->SetVisibility(ESlateVisibility::Visible);
		WidgetTree->RootWidget = HitArea;
	}
	SetVisibility(ESlateVisibility::Visible);
	return Super::RebuildWidget();
}

void UTldmTouchPad::Emit(ETldmPadEvent Type, const FGeometry& Geometry, const FPointerEvent& Event)
{
	LastLocal = FVector2D(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()));
	LastSize = FVector2D(Geometry.GetLocalSize());
	if (OnPad)
	{
		OnPad(Type, LastLocal, LastSize);
	}
}

FReply UTldmTouchPad::Begin(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const int32 Index = static_cast<int32>(Event.GetPointerIndex());
	if (bPressed && Index != Pointer)
	{
		return FReply::Handled(); // a second finger. Mixing the two would make the value jump between them.
	}
	bPressed = true;
	Pointer = Index;
	Emit(ETldmPadEvent::Pressed, Geometry, Event);
	const TSharedPtr<SWidget> Cached = GetCachedWidget();
	return Cached.IsValid() ? FReply::Handled().CaptureMouse(Cached.ToSharedRef()) : FReply::Handled();
}

FReply UTldmTouchPad::Move(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bPressed)
	{
		return FReply::Unhandled();
	}
	if (static_cast<int32>(Event.GetPointerIndex()) != Pointer)
	{
		return FReply::Handled(); // the second finger must not reach a scroll box around the pad
	}
	Emit(ETldmPadEvent::Moved, Geometry, Event);
	return FReply::Handled();
}

FReply UTldmTouchPad::End(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bPressed)
	{
		return FReply::Unhandled();
	}
	if (static_cast<int32>(Event.GetPointerIndex()) != Pointer)
	{
		return FReply::Handled(); // the second finger must not reach a scroll box around the pad
	}
	bPressed = false;
	Emit(ETldmPadEvent::Released, Geometry, Event);
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UTldmTouchPad::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) { return Begin(Geometry, Event); }
FReply UTldmTouchPad::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) { return Move(Geometry, Event); }
FReply UTldmTouchPad::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) { return End(Geometry, Event); }
FReply UTldmTouchPad::NativeOnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) { return Begin(Geometry, Event); }
FReply UTldmTouchPad::NativeOnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) { return Move(Geometry, Event); }
FReply UTldmTouchPad::NativeOnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) { return End(Geometry, Event); }

void UTldmTouchPad::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
	if (bPressed && CaptureLostEvent.PointerIndex == Pointer)
	{
		bPressed = false;
		if (OnPad)
		{
			OnPad(ETldmPadEvent::Released, LastLocal, LastSize);
		}
	}
}
