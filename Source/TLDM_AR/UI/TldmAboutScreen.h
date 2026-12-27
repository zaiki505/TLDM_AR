#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmAboutScreen.generated.h"

class UTextBlock;

/** About tab: a short main page with four categories (Profile, How to play, Settings, Team and course), each on its own sub page. */
UCLASS()
class TLDM_AR_API UTldmAboutScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildMain(UVerticalBox* Content);
	/** What the visitor has learned, points per vehicle and suggested next steps. */
	void BuildProfile(UVerticalBox* Content);
	void BuildGuide(UVerticalBox* Content);
	void BuildTeam(UVerticalBox* Content);
	UWidget* MakeCategoryRow(const FString& Icon, const FString& Title, const FString& Body, ETldmAboutPage Page);
	UWidget* MakeSettings();
	UWidget* MakeCard(UWidget* Content);
	UWidget* MakeMemberRow(const FString& Photo, const FString& Initials, const FString& Name, const FString& Role);

	UPROPERTY() TObjectPtr<UTextBlock> UpdateStatus;
	UPROPERTY() TObjectPtr<UWidget> DownloadButton;
	int32 SeenUpdateRevision = -1;
};
