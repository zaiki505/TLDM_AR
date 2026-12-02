#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmSplashScreen.generated.h"

class UTextBlock;

/**
 * App startup screen, shown for about two seconds after launch.
 * Android's own launch image (Build/Android/res/drawable/splashscreen_portrait.png) covers the
 * engine boot; this page takes over seamlessly with the same artwork and a short animation.
 */
UCLASS()
class TLDM_AR_API UTldmSplashScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY() TObjectPtr<UWidget> Logo;
	UPROPERTY() TObjectPtr<UWidget> Titles;
	UPROPERTY() TObjectPtr<UTextBlock> Dots;
	float Time = 0.f;
};
