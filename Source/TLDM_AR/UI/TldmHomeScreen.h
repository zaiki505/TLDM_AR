#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmHomeScreen.generated.h"

/**
 * First page: one vehicle on its waterline (or its deck), and below it everything the thumb needs.
 * Start in AR is the main action. The three pictures at the bottom choose another vehicle without leaving the page.
 */
UCLASS()
class TLDM_AR_API UTldmHomeScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	/** Draws the page for the chosen vehicle. bArriving lets the vehicle slide in. */
	void Rebuild(bool bArriving);
	UWidget* MakeUpdateBar();
	UWidget* MakePicker();
	bool IsUpdateWaiting() const;

	UPROPERTY() TObjectPtr<UCanvasPanel> Scenery;     // the whole screen
	UPROPERTY() TObjectPtr<UCanvasPanel> Front;       // inside the safe area
	int32 SeenUpdateRevision = -1;
};
