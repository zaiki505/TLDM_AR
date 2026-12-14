#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Core/TldmTypes.h"

class ATldmExhibitActor;

enum class ETldmMissionState : uint8
{
	Idle,
	Running,
	Succeeded,
	Failed
};

/** What happened during one mission tick, for the HUD and sounds. */
enum class ETldmMissionEvent : uint8
{
	None,
	StepDone,
	Succeeded,
	Failed
};

/**
 * Runs one timed Level 3 mission against the placed vehicle.
 * Steps are checked in order; the active step is highlighted in the scene.
 * Score = Points + TimeBonus x (time left / time limit), rounded.
 */
class TLDM_AR_API FTldmMissionRun
{
public:
	void Start(ATldmExhibitActor* InVehicle, const FTldmMission& InMission);
	/** Stops and removes the markers. Nothing is saved. */
	void Abort();
	ETldmMissionEvent Tick(float DeltaSeconds);

	ETldmMissionState GetState() const { return State; }
	bool IsRunning() const { return State == ETldmMissionState::Running; }
	const FTldmMission& GetMission() const { return Mission; }
	int32 GetStepIndex() const { return StepIndex; }
	int32 GetStepCount() const { return Mission.Steps.Num(); }
	FString GetStepLabel() const;
	float GetTimeLeft() const { return FMath::Max(0.f, Mission.TimeLimit - Elapsed); }
	/** 0..1 progress of a step that must be held (Hover). */
	float GetHoldProgress() const;
	int32 GetScore() const { return Score; }

private:
	bool IsStepMet(const FTldmMissionStep& Step) const;

	TWeakObjectPtr<ATldmExhibitActor> Vehicle;
	FTldmMission Mission;
	ETldmMissionState State = ETldmMissionState::Idle;
	int32 StepIndex = 0;
	float Elapsed = 0.f;
	float HoldTime = 0.f;
	int32 Score = 0;
};
