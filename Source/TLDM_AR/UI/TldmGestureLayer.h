#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TldmGestureLayer.generated.h"

class ATldmPlayerController;

/**
 * Full-screen, invisible touch surface that sits behind the AR HUD.
 *
 * Why a widget instead of polling the PlayerController's touch state:
 * on device, touches go through Slate first. A widget receives every finger with its
 * own pointer index, reliably, on every platform. HUD buttons sit on top of this layer,
 * so they still get their own taps; only touches on empty screen reach the gestures.
 *
 * Recognises: tap, one-finger drag in any direction, two-finger pinch + twist + vertical lift, mouse wheel.
 */
UCLASS()
class TLDM_AR_API UTldmGestureLayer : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetController(ATldmPlayerController* InController) { Controller = InController; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual FReply NativeOnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	FReply PointerDown(int32 Pointer, const FGeometry& Geometry, const FPointerEvent& Event);
	FReply PointerMove(int32 Pointer, const FGeometry& Geometry, const FPointerEvent& Event);
	FReply PointerUp(int32 Pointer, const FGeometry& Geometry, const FPointerEvent& Event);

	/** Local widget position -> viewport pixels, which is what AR raycasts expect. */
	FVector2D ToViewportPixels(const FGeometry& Geometry, const FVector2D& Local) const;
	void GetTwoFinger(float& OutDistance, float& OutAngle, FVector2D& OutMidpoint) const;

	UPROPERTY() TObjectPtr<ATldmPlayerController> Controller;

	TMap<int32, FVector2D> Pointers;   // pointer index -> local position
	FVector2D PressLocal = FVector2D::ZeroVector;
	FVector2D LastLocal = FVector2D::ZeroVector;
	double PressTime = 0.0;
	bool bTapCandidate = false;
	bool bHadTwoFingers = false;
	float PinchStartDistance = 1.f;
	float PinchStartAngle = 0.f;
	FVector2D PinchStartMidpoint = FVector2D::ZeroVector;
};
