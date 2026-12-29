#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmSplashScreen.generated.h"

/**
 * Launch page, shown for about two seconds.
 * Android's own launch image (Build/Android/res/drawable*) covers the engine start. It shows the same picture without
 * the words at the bottom, so nothing jumps when this page takes over and the words fade in.
 */
UCLASS()
class TLDM_AR_API UTldmSplashScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY() TObjectPtr<UWidget> Words;
	float Time = 0.f;
};
