#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmARScreen.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class USizeBox;
class UHorizontalBox;
class UVerticalBox;
class UCanvasPanel;
class UPanelWidget;
class UImage;

/**
 * AR page HUD.
 *
 * Layout, top to bottom:
 *   Top bar       back, exhibit name, scene / tracking status
 *   Hint pill     one contextual instruction at a time
 *   Right edge    floating Camera and Reset buttons (shared by both modes)
 *   Explore       animation buttons and the interpretive card, above the mode switch
 *   Operate       status banner, throttle (left thumb), helm (right thumb), triggers (centre)
 *   Bottom        two-option mode switch: Explore | Operate
 *
 * World-space UI (reticle, hotspot pins) lives in the 3D scene; this widget shows their details.
 */
UCLASS()
class TLDM_AR_API UTldmARScreen : public UTldmScreen
{
	GENERATED_BODY()

public:
	/** Called by the controller after any change to mode, camera or placement. */
	void OnModeChanged();
	void ShowHotspot(int32 Index);
	void HideHotspot();

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTopBar(UCanvasPanel* Canvas);
	void BuildCoachAndHint(UCanvasPanel* Canvas);
	void BuildFloatingButtons(UCanvasPanel* Canvas);
	void BuildExplorePanel(UCanvasPanel* Canvas);
	void BuildOperatePanel(UCanvasPanel* Canvas);
	void BuildModeSwitch(UCanvasPanel* Canvas);

	void RebuildModeSwitch();
	void RebuildFloatingButtons();
	void RebuildActions(UPanelWidget* Container, bool bVertical, bool bIncludePatrol);
	void UpdateVisibility();
	void UpdateStatus(float DeltaTime);
	void UpdateActionButtons();
	void UpdateSimulation(float DeltaTime);
	void SetThrottle(float Value);

	// Top bar
	UPROPERTY() TObjectPtr<UTextBlock> BadgeText;
	UPROPERTY() TObjectPtr<UBorder> BadgeDot;

	// Onboarding and hints
	UPROPERTY() TObjectPtr<UWidget> CoachPanel;
	UPROPERTY() TObjectPtr<UTextBlock> CoachTitle;
	UPROPERTY() TObjectPtr<UTextBlock> CoachBody;
	UPROPERTY() TObjectPtr<UTextBlock> CoachDots;
	UPROPERTY() TObjectPtr<UWidget> HintBox;
	UPROPERTY() TObjectPtr<UTextBlock> HintText;

	// Floating camera / reset
	UPROPERTY() TObjectPtr<UVerticalBox> FloatingColumn;

	// Explore
	UPROPERTY() TObjectPtr<UWidget> InfoCard;
	UPROPERTY() TObjectPtr<UTextBlock> InfoTitle;
	UPROPERTY() TObjectPtr<UTextBlock> InfoBody;
	UPROPERTY() TObjectPtr<UTextBlock> InfoPage;
	UPROPERTY() TObjectPtr<UHorizontalBox> ActionRow;

	// Operate
	UPROPERTY() TObjectPtr<UCanvasPanel> OperateLayer;
	UPROPERTY() TObjectPtr<UTextBlock> SimTitle;
	UPROPERTY() TObjectPtr<UTextBlock> SimStats;
	UPROPERTY() TObjectPtr<USizeBox> ThrottleFill;
	UPROPERTY() TObjectPtr<UTextBlock> ThrottleText;
	UPROPERTY() TObjectPtr<UWidget> HelmWheel;
	UPROPERTY() TObjectPtr<UTextBlock> RudderText;
	UPROPERTY() TObjectPtr<UVerticalBox> SimTriggers;

	// Mode switch
	UPROPERTY() TObjectPtr<UHorizontalBox> ModeRow;

	// Live action buttons (either the Explore row or the Operate triggers)
	UPROPERTY() TArray<TObjectPtr<UButton>> ActionButtons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ActionLabels;
	UPROPERTY() TArray<TObjectPtr<UImage>> ActionIcons;
	TArray<ETldmAction> ActionTypes;

	FString LastHint;
	ETldmTracking LastTracking = ETldmTracking::NotStarted;
	bool bLastCameraOn = true;   // forces the first status refresh
	float Time = 0.f;
	float ThrottleValue = 0.f;
	float HelmAngle = 0.f;       // degrees, +-120
	float HelmGrabAngle = 0.f;
	float HelmStartAngle = 0.f;
	bool bHelmHeld = false;
	bool bCoachVisible = false;
};
