#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmAboutScreen.generated.h"

class UTextBlock;

/** About page: what the app is, how to use it, tips, team and course. */
UCLASS()
class TLDM_AR_API UTldmAboutScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UWidget* MakeSettings();
	UWidget* MakeCard(UWidget* Content);
	UWidget* MakeMemberRow(const FString& Initials, const FString& Name, const FString& Role);

	UPROPERTY() TObjectPtr<UTextBlock> UpdateStatus;
	UPROPERTY() TObjectPtr<UWidget> DownloadButton;
	int32 SeenUpdateRevision = -1;
};
