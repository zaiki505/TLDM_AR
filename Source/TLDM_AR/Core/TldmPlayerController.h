#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/TldmTypes.h"
#include "Core/TldmMission.h"
#include "TldmPlayerController.generated.h"

class UTldmGameInstance;
class UTldmProgressSubsystem;
struct FTldmPointsResult;
class UTldmScreen;
class UTldmARScreen;
class UTldmNavBar;
class ATldmARManager;
class ATldmPreviewStudio;
class ATldmExhibitActor;
class ATldmVirtualStage;
class UARPin;
struct FARTraceResult;

/** Where the visitor is in a Level 2 (Discover) round. */
enum class ETldmDiscoverStage : uint8
{
	Idle,       // no round yet
	Finding,    // the app names a part; the visitor taps it from memory
	Answering,  // the part is shown; its question is open
	Finished    // every part of the round has been asked
};

/**
 * App controller. Owns page navigation, the AR page state and gesture handling.
 *
 * AR page state is two independent switches:
 *   Camera:  off = themed virtual scene, model placed automatically.
 *            on  = ARCore passthrough, scan a surface, tap to place.
 *   Mode:    the game level. Explore (Level 1), Discover (Level 2) or Operate (Level 3, "Command").
 *            Works with the camera on or off.
 */
UCLASS()
class TLDM_AR_API ATldmPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATldmPlayerController();

	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

	// ---- Data ------------------------------------------------------------
	UTldmGameInstance* GetTldmGameInstance() const;
	const FTldmExhibit* GetSelectedExhibit() const;
	int32 GetSelectedIndex() const { return SelectedIndex; }

	// ---- Navigation --------------------------------------------------------
	/** Swaps the page with an animated transition. Auto picks slide, rise or fade from where you are going. */
	void ShowScreen(ETldmScreen Screen, ETldmTransition Transition = ETldmTransition::Auto);
	/** Light / dark theme. Saved, and the current page rebuilds in the new colours. */
	void ToggleDarkMode();
	ETldmScreen GetCurrentScreen() const { return CurrentScreenId; }
	/** About tab: which category page shows. Opening About from another page always starts at Main. */
	ETldmAboutPage GetAboutPage() const { return AboutPage; }
	void OpenAboutPage(ETldmAboutPage Page);
	void OpenExhibit(int32 Index);
	/** Select without navigating (used by shortcuts straight into AR). */
	void SelectExhibit(int32 Index);
	/** Opens the AR page. Without a level, a visitor who finished Level 1 starts in Discover, everyone else in Explore. */
	void LaunchAR();
	void LaunchAR(ETldmARMode Level);
	void ExitAR();
	void GoBack();

	// ---- AR page -------------------------------------------------------------
	ATldmARManager* GetARManager() const { return ARManager; }
	ATldmPreviewStudio* GetStudio() const { return Studio; }
	ATldmExhibitActor* GetPlacedExhibit() const { return PlacedExhibit; }
	bool HasPlacedExhibit() const { return PlacedExhibit != nullptr; }

	bool IsCameraOn() const { return bCameraOn; }
	/** Shares of the screen height under the controls at the top and bottom. The virtual view keeps the vehicle between them. */
	void SetCoveredView(float Top, float Bottom, float Tip) { CoveredTop = Top; CoveredBottom = Bottom; CoveredTip = Tip; }
	void ToggleCamera();
	/** Puts the model where the ring is now. */
	void PlaceAtRing();
	/** Camera on: clear the placement and rescan. Camera off: reset the view. Operate: re-centre the vehicle. */
	void ResetView();

	ETldmARMode GetMode() const { return Mode; }
	/** Switches level. Every level is open at any time. Command stands the model upright again. */
	void SetMode(ETldmARMode NewMode);
	/** Explore and Discover both let the visitor move, resize and rotate the model. */
	bool IsInspectMode() const { return Mode == ETldmARMode::Explore || Mode == ETldmARMode::Discover; }
	/** The size is the visitor's to change, except while a mission sets its own view. */
	bool CanResize() const { return IsInspectMode() || (Mode == ETldmARMode::Operate && !MissionRun.IsRunning() && !bMissionViewChanged); }
	bool IsLevelUnlocked(ETldmARMode Level) const;

	// ---- Game progress (CR-01) ---------------------------------------------------
	UTldmProgressSubsystem* GetProgress() const;
	/** Level 1: hotspots read so far for this exhibit (saved across visits). */
	int32 GetReadCount() const;
	/** Level 1: true from the moment the last part is read until the visitor answers the panel about it. */
	bool IsExploreJustDone() const { return bExploreJustDone; }
	void DismissExploreDone() { bExploreJustDone = false; }
	/** The last skin unlocked in this round or mission. Empty id: none. */
	const FTldmSkin& GetNewSkin() const { return NewSkin; }

	/**
	 * Level 2: answers the question of a hotspot. Plays the success or failure cue, saves the best result
	 * and announces any skin the new total unlocks. Returns the points result.
	 */
	FTldmPointsResult AnswerQuiz(int32 HotspotIndex, int32 Choice, bool& bOutCorrect);

	// ---- Level 2 round: find the part from memory, then answer its question --------------
	/** New round: every hotspot once, in a random order. Best results stay saved. */
	void StartDiscoverRound();
	/** Moves on to the next part. Used by Skip, by Continue after a question, and by closing the card. */
	void NextDiscoverTarget();
	ETldmDiscoverStage GetDiscoverStage() const { return DiscoverStage; }
	/** Hotspot index the visitor must find now, or INDEX_NONE. */
	int32 GetDiscoverTarget() const;
	int32 GetDiscoverStep() const { return DiscoverStep; }
	int32 GetDiscoverCount() const { return DiscoverOrder.Num(); }
	/** True when the last part was found on the first try (the only find that earns points). */
	bool WasLastFindCorrect() const { return bLastFindCorrect; }
	/** Misses on the part asked for now. A miss costs nothing; it brings a tip. */
	int32 GetDiscoverMisses() const { return DiscoverMisses; }
	/** Tip after the last miss, empty before any miss. */
	const FString& GetDiscoverTip() const { return DiscoverTip; }
	int32 GetLastFindAward() const { return LastFindAward; }
	int32 GetRoundFound() const { return RoundFound; }
	int32 GetRoundCorrect() const { return RoundCorrect; }
	int32 GetRoundPoints() const { return RoundPoints; }

	// ---- Drift prompt (camera on) -------------------------------------------------------
	/** True while the "Model drifted. Reset?" card should show. */
	bool IsDriftPromptVisible() const { return bDriftPrompt; }
	/** Reset button on the drift card: same as the Reset button. */
	void AcceptDriftReset();
	/** Keep button on the drift card: hides it and stays quiet for a short while. */
	void DismissDriftPrompt();
	/** Saves the skin choice and rebuilds the model and the turntable in it. */
	void SelectSkin(const FString& SkinId);
	const FTldmSkin* GetSelectedSkin() const;

	// ---- Level 3 mission ---------------------------------------------------------
	bool HasMission() const;
	void StartMission();
	void StopMission();
	const FTldmMissionRun& GetMissionRun() const { return MissionRun; }
	/** Points added by the last finished mission (0 if the best score was not beaten). */
	int32 GetLastMissionAward() const { return LastMissionAward; }
	void TriggerAction(ETldmAction Action);

	void SelectHotspot(int32 Index);
	/** Level 1: opens the card of a hotspot, plays its part animation and counts it as read. */
	void OpenHotspot(int32 Index);
	void ClearHotspot();
	int32 GetSelectedHotspot() const { return SelectedHotspot; }

	// ---- Simulation ----------------------------------------------------------
	void SetSimInput(float Throttle, float Rudder);

	// ---- Gestures (sent by UTldmGestureLayer) -------------------------------
	void OnGestureTap(const FVector2D& ViewportPixels);
	/** One-finger drag, both axes as a fraction of screen width. Only the sideways part turns the model. */
	void OnGestureDrag(float DeltaX, float DeltaY);
	void OnGesturePinchStart();
	/** Two-finger update: pinch ratio, twist in degrees, vertical travel as a fraction of screen height (up = positive). */
	void OnGesturePinch(float ScaleRatio, float AngleDeltaDegrees, float LiftFraction);
	void OnGestureWheel(float Delta);

	/** Short-lived message on the AR page, e.g. after a tap that found no surface. */
	void ShowToast(const FString& Message);
	bool GetActiveToast(FString& OutMessage) const;

private:
	void FinishSplash();
	ETldmTransition PickTransition(ETldmScreen From, ETldmScreen To) const;
	void EnterVirtualScene();
	void EnterCameraScene();
	void HandleDesktopKeys(float DeltaTime);
	void HandleTap(const FVector2D& ScreenPos);
	bool TryPlaceAt(const FVector2D& ScreenPos);
	void PlaceExhibit(const FTransform& Hit, const FARTraceResult* Result);
	ATldmExhibitActor* SpawnExhibit(const FTransform& Transform);
	void DestroyPlacedExhibit();
	void NotifyARScreen();
	void CheckExploreDone();
	void TickMission(float DeltaTime);
	/**
	 * Mission zoom: brings every marker of the mission into the clear part of the screen.
	 * Camera on: shrinks the model. Camera off: moves the virtual camera back.
	 */
	void FitMissionView(const FTldmMission& Mission);
	/** Puts back the size or camera position from before the mission. */
	void RestoreMissionView();
	/** Forgets the mission zoom without animating, for example when the model is removed. */
	void ClearMissionView();
	void TickMissionView(float DeltaTime);
	/**
	 * Virtual scene: finds how far the camera must stand back, and move aside in Command, to keep the whole vehicle on screen.
	 * TanX and TanY are half the width and half the height of the view at a distance of 1.
	 */
	void TickFollow(float DeltaTime, float TanX, float TanY);
	/** The virtual camera for the current size, lift and tilt, before any move back or aside. */
	FTransform GetVirtualCamera() const;
	/** The part of the viewport, in pixels, not covered by the Command HUD. */
	FBox2D GetMissionClearRect() const;
	/**
	 * Virtual scene (camera off): the stage takes the model's size, so the vehicle keeps its true size
	 * against the deck, runway or sea, and the view drops by the lift, so the whole scene rises with it.
	 * The stage also turns with the model, so the vehicle always faces the same way along its deck, runway or sea.
	 * Also applies the mission zoom's pull-back.
	 */
	void ApplyVirtualView();
	void AnnounceNewSkins(const FTldmPointsResult& Result);
	/** Level 1 shows every pin. Level 2 hides them, except the part just tapped. */
	void ApplyHotspotMode();
	/** Level 2: a tap while a part is being asked for. */
	void HandleDiscoverTap(const FVector2D& ScreenPos);
	/** Tip after a miss: first the general area, then the way to look from the part tapped, then the pin shows. */
	FString MakeDiscoverTip(const FTldmExhibit& Exhibit, int32 Target, int32 Tapped, int32 Misses) const;
	/** Turns the model left or right (Explore and Discover). The model always stays upright. */
	void TurnModel(float YawDegrees);
	void TickDrift(float DeltaTime);
	UTldmARScreen* GetARScreen() const;
	float GetViewportWidth() const;

	/** Recreates the floating tab bar, for example after a theme change. */
	void RebuildNavBar();

	UPROPERTY() TObjectPtr<UTldmScreen> CurrentScreen;
	/** Persistent floating tab bar, drawn above every page. */
	UPROPERTY() TObjectPtr<UTldmNavBar> NavBar;
	/** Pages playing their exit animation. Kept referenced until they remove themselves. */
	UPROPERTY() TArray<TObjectPtr<UTldmScreen>> OutgoingScreens;
	int32 ScreenZOrder = 0;
	FTimerHandle SplashTimer;
	UPROPERTY() TObjectPtr<ATldmARManager> ARManager;
	UPROPERTY() TObjectPtr<ATldmPreviewStudio> Studio;
	UPROPERTY() TObjectPtr<ATldmVirtualStage> VirtualStage;
	UPROPERTY() TObjectPtr<ATldmExhibitActor> PlacedExhibit;
	UPROPERTY() TObjectPtr<UARPin> CurrentPin;

	ETldmScreen CurrentScreenId = ETldmScreen::Home;
	ETldmAboutPage AboutPage = ETldmAboutPage::Main;
	ETldmARMode Mode = ETldmARMode::Explore;
	bool bCameraOn = false;
	int32 SelectedIndex = 0;
	int32 SelectedHotspot = INDEX_NONE;

	// Gesture state
	float PinchStartScale = 1.f;
	float PinchLastAngle = 0.f;   // twist so far in this pinch, for incremental turning
	float PinchStartLift = 0.f;

	FString ToastMessage;
	double ToastTime = -1000.0;

	bool bExploreJustDone = false;
	FTldmSkin NewSkin;
	/** Where Back on the exhibit page leads. */
	ETldmScreen DetailCameFrom = ETldmScreen::Collection;

	// Level 2 round
	TArray<int32> DiscoverOrder;
	int32 DiscoverStep = 0;
	ETldmDiscoverStage DiscoverStage = ETldmDiscoverStage::Idle;
	bool bLastFindCorrect = false;
	int32 LastFindAward = 0;
	int32 DiscoverMisses = 0;
	FString DiscoverTip;
	int32 RoundFound = 0;
	int32 RoundCorrect = 0;
	int32 RoundPoints = 0;

	// Drift prompt
	float DriftSeconds = 0.f;
	float CalmSeconds = 0.f;
	double DriftSnoozeUntil = 0.0;
	bool bDriftPrompt = false;

	// Level 3
	FTldmMissionRun MissionRun;
	int32 LastMissionAward = 0;

	// Mission zoom
	bool bPinchResizes = false;        // this pinch may change the size
	bool bMissionViewChanged = false;  // the view was changed for a mission and is put back afterwards
	float PreMissionScale = 1.f;
	bool bScaleAnimating = false;
	float ScaleTarget = 1.f;
	TArray<FVector> MissionFitPoints;   // model space
	bool bCameraFitting = false;        // virtual scene: moving back until every marker fits
	bool bCameraRestoring = false;
	float CameraPullBack = 0.f;         // cm behind the stage viewpoint, for a mission's markers
	float FollowBack = 0.f;             // the same, for the vehicle itself. The larger of the two counts
	float FollowSide = 0.f;             // cm to the right
	bool bFollowSettled = false;        // false: the next tick jumps to the right place instead of easing there
	float LastFollowSide = 0.f;
	FVector LastVirtualView = FVector(-1.f); // scale, lift and pull-back last applied, to skip unchanged frames
	float LastVirtualYaw = 0.f;              // turn last applied to the stage, for the same reason
	float CoveredTop = 0.08f;
	float CoveredTip = 0.f; // down to the bottom of a tip while one shows, otherwise 0
	float CoveredBottom = 0.1f;
	float ViewTilt = 0.f;                    // degrees the virtual camera looks down, which moves the vehicle up on screen
	float LastViewTilt = 0.f;
};
