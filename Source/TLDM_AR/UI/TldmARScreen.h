#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "UI/TldmTouchPad.h"
#include "TldmARScreen.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UCanvasPanelSlot;
class UImage;
class UOverlay;
class USizeBox;
class UTextBlock;
class UTldmPinLayer;
class UVerticalBox;

/**
 * AR page. The model comes first: controls are small, sit at the edges, and only those for the moment show.
 *
 *   Top line     Back, what to do now with its progress, and the points. In a mission: step, speed, time and Stop.
 *   Tip          one line below it, after a miss or for a short message
 *   Pins         gold pins on stalks (UTldmPinLayer), behind all controls
 *   Card         a part's text (Explore) or its question (Discover). Grows out of the pin.
 *   Sheet        one panel at the bottom for everything else: placing, start and end of a round or mission, skins, drift
 *   Command      throttle (left thumb), the vehicle's actions, helm (right thumb)
 *   Bottom       level switch, and one Tools button that opens Camera, Skin, Reset and the vehicle's actions
 *
 * NativeTick works out which of these belong on the screen (GetSheet, IsFootShown) and rebuilds a part only when its key changes.
 */
UCLASS()
class TLDM_AR_API UTldmARScreen : public UTldmScreen
{
	GENERATED_BODY()

public:
	/** Called by the controller after any change to mode, camera or placement. */
	void OnModeChanged();
	/** Space taken by the controls during a mission, in layout units. The mission zoom keeps every marker inside what is left. */
	static FMargin GetMissionClearInsets();
	void ShowHotspot(int32 Index);
	void HideHotspot();
	/** The pin under a tap in viewport pixels, or INDEX_NONE. */
	int32 FindPinAt(const FVector2D& ViewportPixels) const;
	/** Marks the place of a wrong tap in Discover. */
	void ShowMiss(const FVector2D& ViewportPixels);
	/** Back key: closes the tools or the skin picker. False if neither is open. */
	bool CloseTopPanel();

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	enum class ESheet : uint8
	{
		None, Scan, Ready, Unsupported, Drift, Skins, ExploreDone, DiscoverStart, RoundDone, Briefing, Won, Lost
	};

	/** A value on a sheet with a small label under it. */
	struct FStat
	{
		FString Value;
		FString Label;
	};

	/** Live buttons for the vehicle's actions, in the tools or beside the helm. */
	struct FActionButton
	{
		TWeakObjectPtr<UButton> Button;
		TWeakObjectPtr<UImage> Icon;
		TWeakObjectPtr<UTextBlock> Label;
		ETldmAction Action = ETldmAction::Rotor;
	};

	// ---- What belongs on the screen now ----
	ESheet GetSheet() const;
	bool IsRunning() const;
	bool IsQuestionOpen() const;
	/** Level switch and Tools button. Hidden while a mission runs or a panel asks for an answer. */
	bool IsFootShown(ESheet Sheet) const;

	// ---- Parts ----
	void BuildCommand(UCanvasPanel* Canvas);
	void BuildModeSwitch(UCanvasPanel* Canvas);
	void RefreshTop(ESheet Sheet);
	void RefreshTip();
	void RefreshSheet(ESheet Sheet);
	void RefreshFoot(ESheet Sheet);
	void RebuildTools();
	void RebuildCommandActions();
	void RebuildCard();
	UWidget* MakeSkinPicker();

	// ---- Builders ----
	/** Round button of tinted glass, drawn 42 wide in a touch area of 48. */
	UWidget* MakeRound(const FString& Icon, ETldmGlassKind Kind, TFunction<void()> OnClick);
	/** Button on a sheet, 48 high. Gold for the main one. */
	UWidget* MakeSheetButton(const FString& Label, bool bMain, TFunction<void()> OnClick);
	/** Two buttons side by side, the main one a little wider. */
	UWidget* MakePair(UWidget* Main, UWidget* Other);
	UWidget* MakeSheetTitle(const FString& Title);
	UWidget* MakeSheetText(const FString& Text);
	/** A row of values with a small label under each. */
	UWidget* MakeStats(const TArray<FStat>& Stats);
	/** "Camouflage skin unlocked" with its picture. Null if no skin was unlocked. */
	UWidget* MakePrize();
	/** One of the vehicle's actions, or a tool: icon above a small label. Lit while it is on. */
	UWidget* MakeTool(const FString& Icon, const FString& Label, const FVector2D& Size, float Radius, bool bOn, bool bOwnGlass,
		TFunction<void()> OnClick, FActionButton* Out = nullptr);
	UWidget* MakeAction(ETldmAction Action, const FVector2D& Size, float Radius, bool bOwnGlass);

	// ---- Movement ----
	void HandleModePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size);
	void TickModeSwitch(float DeltaTime);
	/** The card grows out of its pin like a drop, and runs back into it when it closes. */
	void SetCardOpen(bool bOpen);
	void TickCard(float DeltaTime);
	/** Pin position on this page, from the middle of the screen. Keeps the last known one if the pin is gone. */
	FVector2D FindCardPin();
	void TickPins(ESheet Sheet);
	void UpdateActions();
	void UpdateSimulation(float DeltaTime);
	void UpdateHud();
	void SetThrottle(float Value);
	/** Next or previous part (Explore). */
	void StepHotspot(int32 Direction);
	void SetToolsOpen(bool bOpen);

	UPROPERTY() TObjectPtr<UTldmPinLayer> PinLayer;

	// Top line and tip
	UPROPERTY() TObjectPtr<UOverlay> TopArea;
	UPROPERTY() TObjectPtr<UTextBlock> HudStep;
	UPROPERTY() TObjectPtr<UTextBlock> HudStats;
	UPROPERTY() TObjectPtr<UTextBlock> HudTime;
	UPROPERTY() TObjectPtr<UWidget> TipBox;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> TipSlot;
	UPROPERTY() TObjectPtr<UTextBlock> TipText;
	FString TopKey;
	FString LastTip;

	// Sheet
	UPROPERTY() TObjectPtr<UOverlay> SheetArea;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> SheetSlot;
	ESheet ShownSheet = ESheet::None;
	FString SheetKey;

	// Card
	UPROPERTY() TObjectPtr<UWidget> Card;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> CardSlot;
	UPROPERTY() TObjectPtr<UVerticalBox> CardBody;
	UPROPERTY() TObjectPtr<UWidget> CardGlass;           // full-screen layer that draws the card's glass; null when frosted
	FTldmGlassSpring CardX, CardY, CardHalfX, CardHalfY;
	FVector2D CardPin = FVector2D::ZeroVector;
	int32 CardHotspot = INDEX_NONE;
	float CardAge = 0.f;                                 // seconds since it started to open or close
	bool bCardOpen = false;
	int32 QuizChoice = INDEX_NONE;                       // INDEX_NONE while the question is open
	bool bQuizCorrect = false;
	int32 QuizAward = 0;

	// Command
	UPROPERTY() TObjectPtr<UWidget> CommandRow;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> CommandSlot;
	UPROPERTY() TObjectPtr<UVerticalBox> CommandActions;
	UPROPERTY() TObjectPtr<UWidget> ThrottleKnob;
	UPROPERTY() TObjectPtr<UTextBlock> ThrottleText;
	UPROPERTY() TObjectPtr<UWidget> HelmGrip;
	UPROPERTY() TArray<TObjectPtr<UImage>> HelmArc;
	UPROPERTY() TObjectPtr<UTextBlock> HelmAngleText;
	UPROPERTY() TObjectPtr<UTextBlock> HelmSideText;

	// Level switch and tools
	UPROPERTY() TObjectPtr<UWidget> ModeStack;
	UPROPERTY() TObjectPtr<UWidget> ModeGlass;
	UPROPERTY() TArray<TObjectPtr<UBorder>> ModeFills;   // selected fill, frosted fallback only
	UPROPERTY() TArray<TObjectPtr<UImage>> ModeIcons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ModeLabels;
	FTldmGlassLens ModeLens;
	UPROPERTY() TObjectPtr<UOverlay> ToolsButton;
	UPROPERTY() TObjectPtr<UOverlay> ToolsColumn;
	UPROPERTY() TObjectPtr<UWidget> SkipButton;

	TArray<FActionButton> ActionButtons;

	float ThrottleValue = 0.f;
	float HelmAngle = 0.f;       // degrees, +-120
	float HelmGrabAngle = 0.f;
	float HelmStartAngle = 0.f;
	bool bHelmHeld = false;
	bool bToolsOpen = false;
	bool bSkinsOpen = false;
	bool bFreeDrive = false;     // Command without a mission
	ETldmARMode LastMode = ETldmARMode::Explore;
	float SinceSurface = 100.f;  // seconds since the ring last lay on a surface; keeps the panel from flickering
};
