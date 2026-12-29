#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TldmTouchPad.generated.h"

UENUM()
enum class ETldmPadEvent : uint8
{
	Pressed,
	Moved,
	Released
};

/**
 * Invisible drag surface placed on top of a visual in a UOverlay.
 * Reports pointer position in local space, for both mouse (editor) and touch (phone).
 * Follows one finger at a time.
 * Used by the turntable, the throttle lever and the helm wheel.
 */
UCLASS()
class TLDM_AR_API UTldmTouchPad : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Event, local position, local size. */
	TFunction<void(ETldmPadEvent, const FVector2D&, const FVector2D&)> OnPad;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

private:
	FReply Begin(const FGeometry& Geometry, const FPointerEvent& Event);
	FReply Move(const FGeometry& Geometry, const FPointerEvent& Event);
	FReply End(const FGeometry& Geometry, const FPointerEvent& Event);
	void Emit(ETldmPadEvent Type, const FGeometry& Geometry, const FPointerEvent& Event);

	bool bPressed = false;
	int32 Pointer = INDEX_NONE;   // the finger that went down first; the others do not count
	FVector2D LastLocal = FVector2D::ZeroVector;
	FVector2D LastSize = FVector2D(1.f, 1.f);
};
