#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/TldmTypes.h"
#include "TldmExhibitActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class APlayerController;
class UAudioComponent;

/**
 * One interactive vehicle placed in AR (or shown in the preview turntable).
 *
 * Component hierarchy, and why it is split this way:
 *   AnchorRoot  : pinned to the real-world surface by ARCore. ARCore overwrites its transform every frame.
 *   ModelPivot  : user rotation and pinch scale. Kept separate so ARCore never overwrites user edits.
 *   SimRoot     : simulation movement, hover altitude and wave bob. Moves away from the display base.
 *   parts/pins  : the visible model and hotspot pins, children of SimRoot so they travel with the vehicle.
 */
UCLASS()
class TLDM_AR_API ATldmExhibitActor : public AActor
{
	GENERATED_BODY()

public:
	ATldmExhibitActor();

	virtual void Tick(float DeltaSeconds) override;

	/** Creates the model. Call once after spawning. Skin is optional and recolours the model. */
	void Build(const FTldmExhibit& InData, bool bInPreview, const FTldmSkin* InSkin = nullptr);
	const FTldmExhibit& GetData() const { return Data; }
	bool IsShip() const { return Data.IsShip(); }
	bool IsPlane() const { return Data.IsPlane(); }
	ETldmModelKind GetKind() const { return Data.GetKind(); }

	// User transform (Transform mode)
	void SetUserScale(float InScale);
	/** The same for a vehicle that may be under way. */
	void ResizeInPlace(float InScale);
	float GetUserScale() const { return UserScale; }
	/** Upright model facing InYaw. Clears any tilt. */
	void SetUserYaw(float InYaw);
	float GetUserYaw() const { return UserYaw; }
	/**
	 * Free rotation (Explore and Discover): turns the model by a rotation given in world space,
	 * for example around the camera's up, right or forward axis.
	 */
	void RotateUserWorld(const FQuat& WorldDelta);
	/** Removes tilt and roll and keeps the facing. Used before driving in Command. */
	void LevelUserRotation();
	/** Raises the model above its base, in model-space cm (Explore mode, two-finger drag). */
	void SetUserLift(float InLift);
	float GetUserLift() const { return UserLift; }
	/**
	 * Virtual scene: the whole scene rises with the lift instead of the model alone,
	 * so the model stays on its deck, runway or sea. The controller moves the view for it.
	 */
	void SetLiftWithScene(bool bEnable) { bLiftWithScene = bEnable; }
	/** The part of the lift applied to the model itself, in model-space cm. */
	float GetModelLift() const { return bLiftWithScene ? 0.f : UserLift; }
	/** Back to scale 1, original facing, no lift, vehicle centred. */
	void ResetView();
	/** The soft shadow on the table is only for the camera view. The virtual scene has its own ground and the turntable has none. */
	void SetShadowVisible(bool bVisible);

	// Hotspots
	/** Nearest pin within MaxDistancePx of the tap. bIncludeHidden also finds pins not revealed yet (Discover). */
	int32 FindHotspotAtScreen(const APlayerController* PC, const FVector2D& ScreenPos, float MaxDistancePx, bool bIncludeHidden = false) const;
	/** World position of a part. False if there is no such part. The pins themselves are drawn by UTldmPinLayer. */
	bool GetHotspotWorldLocation(int32 Index, FVector& OutLocation) const;
	void SetHotspotsVisible(bool bVisible) { bHotspotsVisible = bVisible; }
	int32 GetHotspotCount() const { return Data.Hotspots.Num(); }
	/** Whether the pin of this part shows now. */
	bool IsHotspotShown(int32 Index) const { return bHotspotsVisible && (!bDiscoveryMode || IsHotspotRevealed(Index)); }
	/** Discover (Level 2): pins stay hidden until revealed by a tap on that part. */
	void SetDiscoveryMode(bool bEnable) { bDiscoveryMode = bEnable; }
	void SetHotspotRevealed(int32 Index, bool bRevealed);
	bool IsHotspotRevealed(int32 Index) const { return RevealedHotspots.IsValidIndex(Index) && RevealedHotspots[Index]; }
	/**
	 * Plays the part animation named in Exhibits.json ("Rotor", "Radar", "Sonar", "Flaps", "Gun"; "Pulse" moves nothing)
	 * for a few seconds, then restores the part. Only one runs at a time, to protect the frame rate.
	 */
	void PlayPartAnimation(const FString& Animation);

	// Mission markers (Command, Level 3). Placed in the same space as the vehicle's movement.
	void ShowMissionMarkers(const FTldmMission& Mission);
	/** Highlights the active step in gold and hides the finished ones. INDEX_NONE shows all as pending. */
	void SetMissionStep(int32 ActiveStep);
	void ClearMissionMarkers();

	// Animation triggers
	TArray<ETldmAction> GetAvailableActions() const;
	void TriggerAction(ETldmAction Action);
	bool IsActionActive(ETldmAction Action) const;
	/** Short wording for the button. What a tap does depends on the state: Take off, then Land. */
	FString GetActionLabel(ETldmAction Action, bool bActive) const;

	// Simulation mode
	void SetSimulationActive(bool bActive);
	void SetSimInput(float InThrottle, float InRudder);
	void SetAutoPatrol(bool bEnable);
	bool IsAutoPatrol() const { return bAutoPatrol; }
	void CenterVehicle();
	/**
	 * Drives the vehicle back to its start point by itself, quickly (2 seconds at most), facing ahead at the end.
	 * Used when a mission ends or the visitor leaves Command. Any new driving input or CenterVehicle stops it.
	 */
	void ReturnToStart();
	bool IsReturningToStart() const { return bReturning; }
	float GetSpeedKnots() const;
	float GetHeadingDegrees() const;
	/** Position in model space (cm), relative to the start point. Mission steps use the same space. */
	FVector2D GetSimPosition() const { return SimPosition; }
	float GetAltitude() const { return Altitude; }
	bool IsOnGround() const { return Altitude < 1.5f; }
	float GetSpeedFraction() const;
	bool IsRadarOn() const { return bRadarOn; }
	/** Counts how often the visitor has driven against the edge of the driving area. */
	int32 GetBarrierHits() const { return BarrierHits; }
	/** The side of the screen on which that edge lies: 0 left, 1 right, 2 top, 3 bottom. */
	int32 GetBarrierSide() const { return BarrierSide; }
	/** Adds the nearest posts of the fence while it shows, in model space. Returns how much the virtual camera should make room for them, 0 to 1. */
	float AddBarrierPoints(TArray<FVector>& OutPoints) const;

	/**
	 * Mission zoom: the largest scale, from the current scale down to 0.25, at which every model-space point
	 * projects inside ScreenRect (viewport pixels). Leaves the scale unchanged. Returns false when even 0.25
	 * does not fit; OutScale is then 0.25.
	 */
	bool FitPointsToScreen(const TArray<FVector>& ModelPoints, const FBox2D& ScreenRect, float& OutScale);
	/** True when every model-space point projects inside ScreenRect (viewport pixels) with the current view. */
	bool ArePointsOnScreen(const TArray<FVector>& ModelPoints, const FBox2D& ScreenRect) const;

	/** The outermost points of the vehicle as it stands now, tilt and height included, in model space. */
	void GetOutline(TArray<FVector>& OutPoints) const;
	/** Where the vehicle is now. The model transform stays at its start point. */
	FVector GetVehicleLocation() const { return SimRoot->GetComponentLocation(); }
	/** Model space to world space, for the points above and for mission markers. */
	FTransform GetModelTransform() const { return ModelPivot->GetComponentTransform(); }

private:
	/** Finds the points for GetOutline from the parts of the model. */
	void MeasureOutline();
	/**
	 * How far a model-space point lies outside the screen, as a share of the screen width.
	 * 0 when on screen, a large number when behind the camera, below 0 when there is no camera view.
	 */
	float GetViewOverflow(const FVector& ModelPoint) const;
	/** The point on the model's floor under the centre of the screen, in model space. Falls back to the start. */
	FVector2D GetViewHome() const;
	/** True when the vehicle should turn back: past the soft edge of the view, or past the safety range. */
	bool IsPastSoftBoundary(const FVector2D& Pos, float Z) const;
	/** The ship in the virtual scene: it has to stay on the water between the quay and the breakwater. */
	bool IsInHarbour() const { return bLiftWithScene && IsShip(); }
	/** Virtual scene: how far a position is past the space the vehicle may use, in model-space cm. Room makes that space smaller. */
	float PastSceneLimit(const FVector2D& Pos, float Room) const;
	/** Undoes this tick's move when it carries the vehicle further out past the hard edge. */
	void ApplyHardBoundary(const FVector2D& OldPos, float Z, const FVector2D& Home);
	void TickReturnToStart(float DeltaSeconds);
	/** Which way the edge of the driving area lies from here, in model space, and how much further it is until the vehicle stops. */
	FVector2D FindBarrier(float& OutRoom) const;
	/** Shows a red fence where the vehicle meets the edge. Called each tick with whether it is past the point of turning back. */
	void TickBarrier(float DeltaSeconds, bool bAtEdge);
	void BuildBarrier();
	UStaticMeshComponent* AddPart(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale,
		const FRotator& Rotation, const FLinearColor& Color, bool bApplyColor = true);
	USceneComponent* AddPivot(USceneComponent* Parent, const FVector& Location);
	UMaterialInstanceDynamic* GetColorMaterial(const FLinearColor& Color);
	/** Unlit, so a mission marker keeps its colour on the side away from the light. */
	UMaterialInstanceDynamic* GetMarkerMaterial(const FLinearColor& Color);
	/** Default colour, or the skin's primary / secondary colour when a skin sets one. */
	FLinearColor Skinned(const FLinearColor& Default, bool bPrimary) const;
	/** Paints every part of a Blender model with the current skin. */
	void ApplySkinToCustomMesh(const TArray<UStaticMeshComponent*>& Meshes);
	void StopPartAnimation();
	void TickPartAnimation(float DeltaSeconds);
	UStaticMeshComponent* AddMarkerPart(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale,
		const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator);

	void BuildHelicopter(bool bLynx);
	void BuildPlane();
	/** Thin box stretched between two points, for struts and undercarriage legs. */
	UStaticMeshComponent* AddBeam(USceneComponent* Parent, const FVector& From, const FVector& To, float Thickness, const FLinearColor& Color);
	void BuildShip();
	bool BuildCustomMesh();
	void ClearModel();
	/** Height of the middle of the model above its base, so free rotation turns it in place. */
	void ComputePivotHeight();
	/** Applies UserRotation and keeps the pivot point still while the model tips or rolls. */
	void ApplyUserRotation();

	void TickAnimations(float DeltaSeconds);
	void TickMovement(float DeltaSeconds);
	void TickPlaneMovement(float DeltaSeconds);
	/** Poses the plane from its height and speed: tail down at rest, nose up while climbing, banked in turns. */
	void PosePlane(float DeltaSeconds, float ClimbRate, float RudderShare);
	/** Engine loop: pitch and volume follow the rotor, the throttle and the speed. Silent when Sound is off. */
	void TickEngineSound(float DeltaSeconds);

	// Fixed hierarchy
	UPROPERTY(VisibleAnywhere, Category = "Exhibit") TObjectPtr<USceneComponent> AnchorRoot;
	UPROPERTY(VisibleAnywhere, Category = "Exhibit") TObjectPtr<USceneComponent> ModelPivot;
	UPROPERTY(VisibleAnywhere, Category = "Exhibit") TObjectPtr<USceneComponent> SimRoot;
	UPROPERTY(VisibleAnywhere, Category = "Exhibit") TObjectPtr<UStaticMeshComponent> Shadow;

	/** Engine loop for this kind of vehicle. Null in the exhibit page preview, or when the sound file is missing. */
	UPROPERTY() TObjectPtr<UAudioComponent> EngineAudio;
	float EngineVolume = 0.f;
	float EngineEffort = 0.f;   // 0 idle .. 1 full power, smoothed

	// Moving sub-parts (may be null depending on model kind)
	UPROPERTY() TObjectPtr<USceneComponent> RotorPivot;
	UPROPERTY() TObjectPtr<USceneComponent> TailRotorPivot;
	UPROPERTY() TObjectPtr<USceneComponent> RadarPivot;
	UPROPERTY() TObjectPtr<USceneComponent> SonarRing;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SonarDashes; // the ring is a circle of short bars
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> PropPivots;
	UPROPERTY() TObjectPtr<USceneComponent> FlapPivot;
	UPROPERTY() TObjectPtr<USceneComponent> GunPivot;

	// Mission markers: one root per step, parts below it.
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> MarkerRoots;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> MarkerParts;
	TArray<FLinearColor> MarkerColors;

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pivots;

	// Assets
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> MaterialCache;
	UPROPERTY() TObjectPtr<UMaterialInterface> MarkerMaterial;
	UPROPERTY() TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> MarkerMaterialCache;

	FTldmExhibit Data;
	bool bPreview = false;

	// Skin colours for placeholder models
	bool bSkinPrimary = false;
	bool bSkinSecondary = false;
	FLinearColor SkinPrimary = FLinearColor::White;
	FLinearColor SkinSecondary = FLinearColor::White;
	FTldmSkin Skin;

	// User transform
	float UserScale = 1.f;
	float UserYaw = 0.f;
	FQuat UserRotation = FQuat::Identity;  // ModelPivot relative rotation
	float UserLift = 0.f;
	bool bLiftWithScene = false;
	TArray<FVector> Outline;               // outermost points of the vehicle, relative to SimRoot
	float PivotHeight = 15.f;              // model-space cm: free rotation turns around this point, not the base

	// Animation state
	float Time = 0.f;
	bool bRotorOn = false;
	float RotorSpeed = 0.f;     // 0..1
	bool bAirborne = false;
	float Altitude = 0.f;       // cm, model space
	bool bRadarOn = false;
	float SonarTime = -1.f;     // < 0 means no pulse running

	// Edge of the driving area
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BarrierPosts;
	float BarrierTime = -1.f;   // < 0 means no fence showing
	float BarrierTop = 0.f;    // model space
	bool bBarrierDrawn = false; // its material is ready
	int32 BarrierHits = 0;
	int32 BarrierSide = 0;
	bool bFlapsDown = false;
	float FlapAngle = 0.f;      // degrees, trailing edge down

	// Movement state
	bool bSimActive = false;
	bool bAutoPatrol = false;
	float Throttle = 0.f;       // 0..1
	float Rudder = 0.f;         // -1..1
	float Speed = 0.f;          // cm/s, model space
	float Heading = 0.f;        // degrees, model space
	FVector2D SimPosition = FVector2D::ZeroVector;
	float LastSimZ = 0.f;       // height of SimRoot last tick, for the view boundary
	float PlanePitch = 0.f;     // degrees, eased so the nose never jumps
	float PlaneRoll = 0.f;

	// Drive back to the start point
	bool bReturning = false;
	float ReturnTime = 0.f;
	float ReturnDuration = 1.f;
	FVector2D ReturnFrom = FVector2D::ZeroVector;
	float ReturnFromAltitude = 0.f;

	// Hotspots
	bool bHotspotsVisible = true;
	bool bDiscoveryMode = false;
	TArray<bool> RevealedHotspots;

	// Part animation started by a hotspot (Discover)
	FString PartAnim;
	float PartAnimTime = -1.f;      // < 0 means none running
	float PartAnimDuration = 0.f;
	bool bPartAnimRestore = false;  // state to put back when it ends
	float GunYaw = 0.f;
};
