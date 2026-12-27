#include "UI/TldmBackdropCapture.h"
#include "Slate/SPostBufferUpdate.h"

TSharedRef<SWidget> UTldmBackdropCapture::RebuildWidget()
{
	Capture = SNew(SPostBufferUpdate).bUsePaintGeometry(true);
	ESlatePostRT Buffers[] = { ESlatePostRT::ESlatePostRT_0 };
	Capture->SetBuffersToUpdate(MakeArrayView(Buffers));
	return Capture.ToSharedRef();
}

void UTldmBackdropCapture::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Capture.Reset();
}
