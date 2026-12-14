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
	void OpenExhibit(int32 Index);
	/** Select without navigating (used by shortcuts straight into AR). */
	void SelectExhibit(int32 Index);
	void LaunchAR();
	void ExitAR();
	void GoBack();

	// ---- AR page -------------------------------------------------------------
	ATldmARManager* GetARManager() const { return ARManager; }
	ATldmPreviewStudio* GetStudio() const { return Studio; }
	ATldmExhibitActor* GetPlacedExhibit() const { return PlacedExhibit; }
	bool HasPlacedExhibit() const { return PlacedExhibit != nullptr; }

	bool IsCameraOn() const { return bCameraOn; }
	void ToggleCamera();
	/** Camera on: clear the placement and rescan. Camera off: reset the view. Operate: re-centre the vehicle. */
	void ResetView();

	ETldmARMode GetMode() const { return Mode; }
	/** Switches level. Discover stays locked until Explore is finished for this exhibit. */
	void SetMode(ETldmARMode NewMode);
	/** Explore and Discover both let the visitor move, resize and rotate the model. */
	bool IsInspectMode() const { return Mode == ETldmARMode::Explore || Mode == ETldmARMode::Discover; }
	bool IsLevelUnlocked(ETldmARMode Level) const;

	// ---- Game progress (CR-01) ---------------------------------------------------
	UTldmProgressSubsystem* GetProgress() const;
	/** Level 1 checklist for this visit. */
	bool HasPlacedOnce() const { return bDidPlace; }
	bool HasScaledOnce() const { return bDidScale; }
	bool HasRotatedOnce() const { return bDidRotate; }
	/**
	 * Level 2: answers the question of a hotspot. Plays the success or failure cue, saves the best result
	 * and announces any skin the new total unlocks. Returns the points result.
	 */
	FTldmPointsResult AnswerQuiz(int32 HotspotIndex, int32 Choice, bool& bOutCorrect);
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
	void ClearHotspot();
	int32 GetSelectedHotspot() const { return SelectedHotspot; }

	// ---- Simulation ----------------------------------------------------------
	void SetSimInput(float Throttle, float Rudder);

	float GetSmoothedFPS() const { return SmoothedFPS; }

	// ---- Gestures (sent by UTldmGestureLayer) -------------------------------
	void OnGestureTap(const FVector2D& ViewportPixels);
	/** Horizontal one-finger drag, as a fraction of screen width. */
	void OnGestureDrag(float DeltaFraction);
	void OnGesturePinchStart();
	/** Two-finger update: pinch ratio, twist in degrees, vertical travel as a fraction of screen height (up = positive). */
	void OnGesturePinch(float ScaleRatio, float AngleDeltaDegrees, float LiftFraction);
	void OnGestureWheel(float Delta);

	/** Short-lived message for the HUD hint pill, e.g. after a tap that found no surface. */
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
	void TickExploreChecklist();
	void TickMission(float DeltaTime);
	void AnnounceNewSkins(const FTldmPointsResult& Result);
	/** Reveals in the model the hotspots this visitor already found on an earlier visit. */
	void ApplySavedHotspots();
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
	ETldmARMode Mode = ETldmARMode::Explore;
	bool bCameraOn = false;
	int32 SelectedIndex = 0;
	int32 SelectedHotspot = INDEX_NONE;
	float SmoothedFPS = 30.f;

	// Gesture state
	float PinchStartScale = 1.f;
	float PinchStartYaw = 0.f;
	float PinchStartLift = 0.f;

	FString ToastMessage;
	double ToastTime = -1000.0;

	// Level 1 checklist, per visit to the AR page
	bool bDidPlace = false;
	bool bDidScale = false;
	bool bDidRotate = false;
	float RotateTotal = 0.f;     // degrees turned by the visitor this visit

	// Level 3
	FTldmMissionRun MissionRun;
	int32 LastMissionAward = 0;
};
