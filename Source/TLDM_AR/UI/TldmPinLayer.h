#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "TldmPinLayer.generated.h"

class ATldmPlayerController;

/**
 * The gold pins of the AR page. They are drawn on the screen, not in the 3D scene: each pin stands on a stalk that
 * leads to its part, and the pins keep a finger's width between them however small the model is.
 *
 * The layer fills the whole screen and takes no touches. The controller asks FindPinAt about each tap.
 */
UCLASS()
class TLDM_AR_API UTldmPinLayer : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetController(ATldmPlayerController* InController) { Controller = InController; }

	/** False while a panel or the tools cover the scene. */
	bool bWanted = true;
	/** Space taken by the controls, in layout units. Pins stay out of it. */
	FMargin Covered = FMargin(0.f);

	/** The pin under a tap, or INDEX_NONE. Position in layout units. */
	int32 FindPinAt(const FVector2D& Position) const;
	/** Shows a ring for a moment where a tap missed the part. */
	void ShowMiss(const FVector2D& Position);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FPin
	{
		FVector2D Part = FVector2D::ZeroVector;   // where the part is on the screen
		FVector2D Reach = FVector2D::ZeroVector;  // from the part to the dot
		bool bPlaced = false;
		bool bShown = false;
		bool bRead = false;
		bool bSelected = false;
	};

	TWeakObjectPtr<ATldmPlayerController> Controller;
	TArray<FPin> Pins;
	FVector2D MissAt = FVector2D::ZeroVector;
	float MissAge = 100.f;
	FSlateBrush Disc;
	FSlateBrush Bar;
	FSlateBrush MissRing;
};
