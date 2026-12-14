#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ARTraceResult.h"
#include "Core/TldmTypes.h"
#include "TldmARManager.generated.h"

class UARSessionConfig;
class UARPin;
class ATldmReticle;
class UStaticMeshComponent;

/**
 * Owns the ARCore session: start/stop, tracking state, plane raycasts, reticle and pins.
 *
 * Desktop preview: in the editor (or any device without ARCore) the same API is served by a
 * virtual floor at Z = 0 and a fixed camera. That lets the whole app be tested with Play In Editor,
 * so the team only needs a phone for final AR checks.
 */
UCLASS()
class TLDM_AR_API ATldmARManager : public AActor
{
	GENERATED_BODY()

public:
	ATldmARManager();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void StartSession();
	void StopSession();
	bool IsSessionActive() const { return bActive; }
	bool IsDesktopMode() const { return bDesktopMode; }

	ETldmTracking GetTracking() const { return Tracking; }

	/** Raycast against detected horizontal planes. Returns false if nothing valid was hit. */
	bool TraceScreen(const FVector2D& ScreenPos, FTransform& OutHit, FARTraceResult& OutResult) const;

	/** Result of the per-frame trace through the screen centre (drives the reticle). */
	bool HasCenterHit() const { return bCenterHit; }
	const FTransform& GetCenterHitTransform() const { return CenterHit; }
	const FARTraceResult& GetCenterHitResult() const { return CenterResult; }

	/** Anchors a component to the real world. Returns null in desktop mode. */
	UARPin* PinComponent(USceneComponent* Component, const FTransform& WorldTransform, const FARTraceResult* TraceResult);
	void RemovePin(UARPin* Pin);

	void SetReticleWanted(bool bWanted) { bReticleWanted = bWanted; }

	/**
	 * True if a tracked floor or table plane lies within MaxDistance (cm) of WorldPoint.
	 * Used to notice a model that has drifted away from the real surface. Always true on desktop.
	 */
	bool IsNearTrackedSurface(const FVector& WorldPoint, float MaxDistance) const;

private:
	void UpdateTracking(float DeltaSeconds);
	void UpdateReticle();
	bool GetViewportCenter(FVector2D& OutCenter) const;

	UPROPERTY() TObjectPtr<UARSessionConfig> SessionConfig;
	UPROPERTY() TObjectPtr<ATldmReticle> Reticle;
	UPROPERTY(VisibleAnywhere, Category = "AR") TObjectPtr<UStaticMeshComponent> DesktopFloor;
	UPROPERTY() FARTraceResult CenterResult;

	FTransform CenterHit = FTransform::Identity;
	ETldmTracking Tracking = ETldmTracking::NotStarted;
	float SessionTime = 0.f;
	bool bActive = false;
	bool bDesktopMode = false;
	bool bCenterHit = false;
	bool bReticleWanted = true;
};
