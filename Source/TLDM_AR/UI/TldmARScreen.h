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
 *   Prompt       Discover only: which part to find and what to do, with the tip after a miss. Comes in large, then settles.
 *   Tip          one line below, for a short message
 *   Pins         gold pins on stalks (UTldmPinLayer), behind all controls
 *   Card         a part's text (Explore) or its question (Discover). Grows out of the pin.
 *   Sheet        one panel at the bottom for everything else: placing, start and end of a round or mission, drift
 *   Skins        grows out of the tools, or out of the Tools button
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
		TWeakObjectPtr<UWidget> Glass;
		TWeakObjectPtr<UImage> Icon;
		TWeakObjectPtr<UTextBlock> Label;
		ETldmAction Action = ETldmAction::Rotor;
	};

	/**
	 * A panel whose glass is liquid: it grows out of its home (a pin, the Tools button) and runs back into it.
	 * While a finger holds the panel, glass and content stretch along with it. All places are measured from the middle of the page.
	 */
	struct FMorph
	{
		TWeakObjectPtr<UWidget> Glass;     // full-page layer that draws the glass; null when frosted
		TWeakObjectPtr<UWidget> Panel;     // the words and buttons
		float HomeHalf = 0.f;              // half size at home
		float DropShare = 1.2f;            // size of the second drop, which stays at home and is taken in, as a share of HomeHalf
		float DropSeconds = 0.24f;
		FTldmGlassSpring X, Y, HalfX, HalfY;
		FVector2D Home = FVector2D::ZeroVector;
		FVector2D Rest = FVector2D::ZeroVector;      // where the open panel lies
		FVector2D RestHalf = FVector2D::ZeroVector;
		FTldmGlassSpring ScaleX, ScaleY, PullX, PullY;
		FVector2D Press = FVector2D::ZeroVector;
		FVector2D Shift = FVector2D::ZeroVector;     // how far the content is drawn from its place in the layout
		float Age = 0.f;                   // seconds since it started to open or close
		bool bOpen = false;
		bool bHeld = false;
		bool bNewWords = false;            // the text was just rebuilt; it has its line breaks one frame later
		bool bTookOver = false;            // it started as another panel, so it must not fade in
	};

	/** One button of the Tools menu: a drop of glass of its own that leaves the Tools button and runs back into it. */
	struct FToolDrop
	{
		TWeakObjectPtr<UWidget> Holder;    // icon and label, carried by the drop
		TWeakObjectPtr<UButton> Button;    // gives way under the finger, and the drop with it
		FTldmGlassSpring X, Y, Size;       // from the middle of the page; Size 1 is full size
		bool bGone = false;                // the skin picker grew out of this one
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
	/** Discover: "Find the radar", what to do, and the tip after a miss. */
	void RefreshPrompt(ESheet Sheet, float DeltaTime);
	void RefreshTip();
	void RefreshSkins(ESheet Sheet);
	void RefreshSheet(ESheet Sheet);
	void RefreshFoot(ESheet Sheet);
	void RebuildTools();
	void RebuildCommandActions();
	void RebuildCard();
	UWidget* MakeSkinPicker();

	// ---- Builders ----
	/** Round button of tinted glass, drawn 42 wide in a touch area of 48. */
	UWidget* MakeRound(const FString& Icon, TFunction<void()> OnClick);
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
	UWidget* MakeTool(const FString& Icon, const FString& Label, const FVector2D& Size, float Radius, bool bOn, bool bInMenu,
		TFunction<void()> OnClick, FActionButton* Out = nullptr);
	/** Adds a tool to the open menu. */
	void AddTool(UVerticalBox* Column, UWidget* Tool);
	/** Dark glass, or light glass while the thing is on. */
	void SetLit(UWidget* Glass, UButton* Button, bool bOn);
	UWidget* MakeAction(ETldmAction Action, const FVector2D& Size, float Radius, bool bInMenu);

	// ---- Movement ----
	void TickThrottle(float DeltaTime);
	void HandleModePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size);
	void TickModeSwitch(float DeltaTime);
	/** Full-page glass layer for a panel, behind all controls. */
	UWidget* AddMorphGlass(UCanvasPanel* Root, float Radius, ETldmGlassKind Kind = ETldmGlassKind::Panel);
	void SetUpMorph(FMorph& Morph, UWidget* Glass);
	void SetToolsShown(bool bShow);
	void TickTools(float DeltaTime);
	/** Where a tool rests in the open menu, from the middle of the page. */
	FVector2D FindToolRest(int32 Index);
	/** Top edge of the open Tools menu, on this page. */
	float GetToolsTop();
	void SetMorphOpen(FMorph& Morph, bool bOpen);
	void TickMorph(FMorph& Morph, float DeltaTime);
	void TickFinger();
	/** Top edge of an open panel at rest, on this page. */
	float GetMorphTop(const FMorph& Morph) const;
	/** Middle of the Tools button, from the middle of the page. Keeps the last known one while the button is hidden. */
	FVector2D FindToolsHome();
	/** Pin position on this page, from the middle of the screen. Keeps the last known one if the pin is gone. */
	FVector2D FindCardPin();
	void TickPins(ESheet Sheet);
	void UpdateActions();
	void UpdateSimulation(float DeltaTime);
	void UpdateHud();
	void AddBarrierGlow(UCanvasPanel* Root);
	/** Red light on the side of the screen where the vehicle has met the edge of its area. */
	void TickBarrierGlow(float DeltaTime);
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
	UPROPERTY() TObjectPtr<UWidget> Prompt;
	UPROPERTY() TObjectPtr<UTextBlock> PromptTitle;
	UPROPERTY() TObjectPtr<UTextBlock> PromptText;
	int32 PromptStep = INDEX_NONE;                       // part of the round that has been announced
	float PromptAge = 0.f;
	bool bPromptSettled = true;
	UPROPERTY() TObjectPtr<UWidget> TipStack;            // prompt and tip, one below the other
	UPROPERTY() TObjectPtr<UWidget> TipBox;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> TipSlot;
	UPROPERTY() TObjectPtr<UTextBlock> TipText;
	FString TopKey;
	FString LastTip;
	FString SkippedTip;              // came just before a new Discover part, which it would cover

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
	FMorph CardMorph;
	FVector2D CardPin = FVector2D::ZeroVector;
	int32 CardHotspot = INDEX_NONE;
	int32 QuizChoice = INDEX_NONE;                       // INDEX_NONE while the question is open
	bool bQuizCorrect = false;
	int32 QuizAward = 0;

	// Command
	UPROPERTY() TObjectPtr<UWidget> CommandRow;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> CommandSlot;
	UPROPERTY() TObjectPtr<UVerticalBox> CommandActions;
	UPROPERTY() TObjectPtr<UWidget> ThrottleKnob;
	UPROPERTY() TObjectPtr<UWidget> ThrottleWords;
	UPROPERTY() TArray<TObjectPtr<UWidget>> ThrottleMarks;
	FTldmLensTop ThrottleTop;
	FTldmGlassPiece ThrottleLens;    // where the lifted knob is
	FTldmGlassSpring ThrottleLift;   // 1 while the throttle is held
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
	TWeakObjectPtr<UWidget> ToolsGlass;                  // full-page layer that draws the drops; null when frosted
	TArray<FToolDrop> ToolDrops;                         // from the top down
	TWeakObjectPtr<UButton> LastToolButton;              // made by MakeTool for the menu
	float ToolsAge = 0.f;
	bool bToolsShown = false;
	FVector2D ToolsHome = FVector2D::ZeroVector;
	UPROPERTY() TObjectPtr<UOverlay> SkinsPanel;
	FMorph SkinsMorph;
	FString SkinsKey;
	UPROPERTY() TObjectPtr<UWidget> SkipButton;

	// The finger, for panels that stretch with it
	FVector2D FingerAt = FVector2D::ZeroVector;
	bool bFingerDown = false;
	bool bFingerNew = false;                             // it went down in this frame

	TArray<FActionButton> ActionButtons;

	UPROPERTY() TArray<TObjectPtr<UWidget>> BarrierGlows; // left, right, top, bottom
	int32 BarrierHits = MAX_int32;                       // counted before this page opened: no cue for those
	float BarrierAge = 100.f;
	double BarrierTold = -100.0;                         // when the tip last explained it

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
