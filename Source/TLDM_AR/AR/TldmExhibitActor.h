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

	/** Creates the model. Call once after spawning. */
	void Build(const FTldmExhibit& InData, bool bInPreview);
	const FTldmExhibit& GetData() const { return Data; }
	bool IsShip() const { return Data.IsShip(); }
	bool IsPlane() const { return Data.IsPlane(); }
	ETldmModelKind GetKind() const { return Data.GetKind(); }

	// User transform (Transform mode)
	void SetUserScale(float InScale);
	float GetUserScale() const { return UserScale; }
	void SetUserYaw(float InYaw);
	float GetUserYaw() const { return UserYaw; }
	/** Raises the model above its base, in model-space cm (Explore mode, two-finger drag). */
	void SetUserLift(float InLift);
	float GetUserLift() const { return UserLift; }
	/** Back to scale 1, original facing, no lift, vehicle centred. */
	void ResetView();
	/** The dark display base is hidden in the virtual scene, where the deck or sea replaces it. */
	void SetBaseVisible(bool bVisible);

	// Hotspots (Interact mode)
	int32 FindHotspotAtScreen(const APlayerController* PC, const FVector2D& ScreenPos, float MaxDistancePx) const;
	void SetSelectedHotspot(int32 Index);
	void SetHotspotsVisible(bool bVisible) { bHotspotsVisible = bVisible; }
	int32 GetHotspotCount() const { return Data.Hotspots.Num(); }

	// Animation triggers
	TArray<ETldmAction> GetAvailableActions() const;
	void TriggerAction(ETldmAction Action);
	bool IsActionActive(ETldmAction Action) const;
	/** Wording depends on the vehicle: a plane starts engines, a helicopter starts its rotor. */
	FString GetActionLabel(ETldmAction Action, bool bActive) const;

	// Simulation mode
	void SetSimulationActive(bool bActive);
	void SetSimInput(float InThrottle, float InRudder);
	void SetAutoPatrol(bool bEnable);
	bool IsAutoPatrol() const { return bAutoPatrol; }
	void CenterVehicle();
	float GetSpeedKnots() const;
	float GetHeadingDegrees() const;

private:
	UStaticMeshComponent* AddPart(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale,
		const FRotator& Rotation, const FLinearColor& Color, bool bApplyColor = true);
	USceneComponent* AddPivot(USceneComponent* Parent, const FVector& Location);
	UMaterialInstanceDynamic* GetColorMaterial(const FLinearColor& Color);

	void BuildHelicopter(bool bLynx);
	void BuildPlane();
	/** Thin box stretched between two points, for struts and undercarriage legs. */
	UStaticMeshComponent* AddBeam(USceneComponent* Parent, const FVector& From, const FVector& To, float Thickness, const FLinearColor& Color);
	void BuildShip();
	bool BuildCustomMesh();
	void BuildHotspots();
	void ClearModel();

	void TickAnimations(float DeltaSeconds);
	void TickMovement(float DeltaSeconds);
	void TickPlaneMovement(float DeltaSeconds);
	void TickHotspots(float DeltaSeconds);

	// Fixed hierarchy
	UPROPERTY(VisibleAnywhere, Category = "Exhibit") TObjectPtr<USceneComponent> AnchorRoot;
	UPROPERTY(VisibleAnywhere, Category = "Exhibit") TObjectPtr<USceneComponent> ModelPivot;
	UPROPERTY(VisibleAnywhere, Category = "Exhibit") TObjectPtr<USceneComponent> SimRoot;
	UPROPERTY(VisibleAnywhere, Category = "Exhibit") TObjectPtr<UStaticMeshComponent> BaseDisc;

	// Moving sub-parts (may be null depending on model kind)
	UPROPERTY() TObjectPtr<USceneComponent> RotorPivot;
	UPROPERTY() TObjectPtr<USceneComponent> TailRotorPivot;
	UPROPERTY() TObjectPtr<USceneComponent> RadarPivot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SonarRing;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> PropPivots;
	UPROPERTY() TObjectPtr<USceneComponent> FlapPivot;

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pivots;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> HotspotPins;

	// Assets
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> MaterialCache;

	FTldmExhibit Data;
	bool bPreview = false;

	// User transform
	float UserScale = 1.f;
	float UserYaw = 0.f;
	float UserLift = 0.f;

	// Animation state
	float Time = 0.f;
	bool bRotorOn = false;
	float RotorSpeed = 0.f;     // 0..1
	bool bAirborne = false;
	float Altitude = 0.f;       // cm, model space
	bool bRadarOn = false;
	float SonarTime = -1.f;     // < 0 means no pulse running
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

	// Hotspots
	int32 SelectedHotspot = INDEX_NONE;
	bool bHotspotsVisible = true;
};
