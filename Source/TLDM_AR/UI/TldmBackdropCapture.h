#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "TldmBackdropCapture.generated.h"

/**
 * Invisible widget that copies whatever is already drawn inside its rectangle into Slate post buffer 0.
 * A material on a widget drawn after it can then read, blur and bend that picture (see Tools/LiquidGlass).
 * Needs Slate.CopyBackbufferToSlatePostRenderTargets=1 in DefaultEngine.ini. Collapse it to stop the copy.
 */
UCLASS()
class TLDM_AR_API UTldmBackdropCapture : public UWidget
{
	GENERATED_BODY()

public:
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	TSharedPtr<class SPostBufferUpdate> Capture;
};
