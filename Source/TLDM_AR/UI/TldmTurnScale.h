#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "TldmTurnScale.generated.h"

/**
 * The scale in front of the turntable on the exhibit page: the front half of a ring of marks, seen from slightly above.
 * It turns with the vehicle, so a drag moves the marks along with the finger.
 */
UCLASS()
class TLDM_AR_API UTldmTurnScale : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The vehicle's turn in degrees. */
	float Yaw = 0.f;

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateBrush Bar;
};
