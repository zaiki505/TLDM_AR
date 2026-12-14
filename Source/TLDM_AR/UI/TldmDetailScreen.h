#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmDetailScreen.generated.h"

class UTextBlock;

/** Exhibit Detail (pre-AR inspection): drag turntable, game progress, skins, service record, components accordion, sticky Launch AR. */
UCLASS()
class TLDM_AR_API UTldmDetailScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UWidget* MakeTurntable();
	UWidget* MakeAccordionItem(int32 Index, const FTldmHotspot& Hotspot);
	/** Level progress for this exhibit and the visitor's total points. */
	UWidget* MakeProgressCard(const FTldmExhibit& Exhibit);
	/** Skin options: unlocked ones can be chosen, locked ones show the points still needed. */
	UWidget* MakeSkinsCard(const FTldmExhibit& Exhibit);

	UPROPERTY() TObjectPtr<UTextBlock> AngleText;
	UPROPERTY() TArray<TObjectPtr<UWidget>> AccordionBodies;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> AccordionSigns;

	float LastDragX = 0.f;
	float IdleTime = 0.f;
	bool bDragging = false;
};
