#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "UI/TldmTouchPad.h"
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
 *   Level panel   Level 1 checklist, or the Level 2 part to find with tips (top left, below the hint)
 *   Explore       animation buttons, above the level switch
 *   Card          interpretive card: hotspot text (Level 1), or found part and its question (Level 2)
 *   Drift card    "Model drifted. Reset?" when the camera is on and the model left its surface or the view
 *   Command       status banner, mission card, throttle (left thumb), helm (right thumb), triggers (centre)
 *   Bottom        three-level switch: Explore | Discover | Command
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
	/** Camera, Reset and Skin buttons. Called again when the camera or the skin changes. */
	void RebuildFloatingButtons();
	/**
	 * Command HUD: the space taken by the mission card at the top and by the throttle and helm at the bottom,
	 * in slate units. The mission zoom keeps every marker inside what is left.
	 */
	static FMargin GetMissionClearInsets();
	void ShowHotspot(int32 Index);
	void HideHotspot();

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	enum class EQuizView : uint8 { Closed, Asking, Answered };

	void BuildTopBar(UCanvasPanel* Canvas);
	void BuildLevelPanel(UCanvasPanel* Canvas);
	void BuildMissionPanel(UCanvasPanel* Canvas);
	void RefreshLevelPanel();
	void RefreshMissionPanel();
	void RefreshPoints();
	void RebuildQuizArea();
	void UpdateMissionHud();
	/** Next or previous hotspot (Level 1). */
	void StepHotspot(int32 Direction);
	/** Pill button of tinted glass that lifts under the thumb. Tint alpha 0 gives a neutral one. */
	UWidget* MakeHudButton(const FString& Label, const FLinearColor& Tint, const FLinearColor& Foreground, TFunction<void()> OnClick);
	/** Row of the Level 1 checklist: check mark when done, empty ring when not. */
	UWidget* MakeCheckRow(const FString& Label, bool bDone);
	void BuildCoachAndHint(UCanvasPanel* Canvas);
	void BuildFloatingButtons(UCanvasPanel* Canvas);
	void BuildExplorePanel(UCanvasPanel* Canvas);
	void BuildOperatePanel(UCanvasPanel* Canvas);
	void BuildModeSwitch(UCanvasPanel* Canvas);
	/** "Model drifted. Reset?" card, camera on only. */
	void BuildDriftCard(UCanvasPanel* Canvas);

	/** Dark glass over the scene, and the round or square icon button that sits on it. */
	UWidget* MakeInsetIcon(const FString& Icon, float IconSize, float Radius, TFunction<void()> OnClick);
	void RefreshModeSwitch();
	void HandleModePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size);
	void TickModeSwitch(float DeltaTime);
	/** The hotspot card grows out of its pin like a drop, and runs back into it when it closes. */
	void SetCardOpen(bool bOpen);
	void TickCard(float DeltaTime);
	/** Pin position on this page, from the middle of the screen. Keeps the last known one if the pin is gone. */
	FVector2D FindCardPin();
	void RebuildActions(UPanelWidget* Container, bool bVertical, bool bIncludePatrol);
	void UpdateVisibility();
	void UpdateStatus(float DeltaTime);
	void UpdateActionButtons();
	void UpdateSimulation(float DeltaTime);
	void SetThrottle(float Value);

	// Top bar
	UPROPERTY() TObjectPtr<UTextBlock> BadgeText;
	UPROPERTY() TObjectPtr<UBorder> BadgeDot;
	UPROPERTY() TObjectPtr<UTextBlock> PointsText;

	// Level panel (Level 1 checklist, Level 2 progress)
	UPROPERTY() TObjectPtr<UWidget> LevelPanel;
	UPROPERTY() TObjectPtr<UVerticalBox> LevelBody;

	// Level 2 question, inside the interpretive card
	UPROPERTY() TObjectPtr<UVerticalBox> QuizArea;
	UPROPERTY() TObjectPtr<UWidget> InfoNav;

	// Level 3 mission
	UPROPERTY() TObjectPtr<UWidget> MissionCard;
	UPROPERTY() TObjectPtr<UVerticalBox> MissionBody;
	UPROPERTY() TObjectPtr<UTextBlock> MissionTimerText;
	UPROPERTY() TObjectPtr<UTextBlock> MissionStepText;

	// Onboarding and hints
	UPROPERTY() TObjectPtr<UWidget> CoachPanel;
	UPROPERTY() TObjectPtr<UTextBlock> CoachTitle;
	UPROPERTY() TObjectPtr<UTextBlock> CoachBody;
	UPROPERTY() TObjectPtr<UTextBlock> CoachDots;
	UPROPERTY() TObjectPtr<UWidget> HintBox;
	UPROPERTY() TObjectPtr<UTextBlock> HintText;

	// Drift prompt
	UPROPERTY() TObjectPtr<UWidget> DriftCard;

	// Floating camera / reset
	UPROPERTY() TObjectPtr<UVerticalBox> FloatingColumn;

	// Explore
	UPROPERTY() TObjectPtr<UWidget> InfoCard;
	UPROPERTY() TObjectPtr<UWidget> CardGlass;           // full-screen layer that draws the card's glass; null when frosted
	FTldmGlassSpring CardX, CardY, CardHalfX, CardHalfY;
	FVector2D CardPin = FVector2D::ZeroVector;
	int32 CardHotspot = INDEX_NONE;
	float CardAge = 0.f;                                 // seconds since it started to open or close
	bool bCardOpen = false;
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
	UPROPERTY() TObjectPtr<UWidget> ModeGlass;
	UPROPERTY() TArray<TObjectPtr<UBorder>> ModeFills;   // selected fill, frosted fallback only
	UPROPERTY() TArray<TObjectPtr<UImage>> ModeIcons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ModeLabels;
	FTldmGlassLens ModeLens;

	// Live action buttons (either the Explore row or the Operate triggers)
	UPROPERTY() TArray<TObjectPtr<UWidget>> ActionGlass;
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

	// Game state shown last, so panels only rebuild when something changed
	FString LevelPanelKey;
	FString MissionPanelKey;
	int32 LastPointsRevision = -1;
	EQuizView QuizView = EQuizView::Closed;
	int32 QuizHotspot = INDEX_NONE;
	int32 QuizChoice = INDEX_NONE;
	bool bQuizCorrect = false;
	int32 QuizAward = 0;
	bool bMissionCardHidden = false;
};
