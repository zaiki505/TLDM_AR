#include "Core/TldmMission.h"
#include "AR/TldmExhibitActor.h"

namespace
{
	constexpr float DefaultTakeOffAltitude = 15.f; // cm, model space
	constexpr float RestSpeed = 0.3f;              // share of top speed that counts as "stopped" for a landing
}

void FTldmMissionRun::Start(ATldmExhibitActor* InVehicle, const FTldmMission& InMission)
{
	Abort();
	if (!InVehicle || !InMission.IsValid())
	{
		return;
	}
	Vehicle = InVehicle;
	Mission = InMission;
	State = ETldmMissionState::Running;
	StepIndex = 0;
	Elapsed = 0.f;
	HoldTime = 0.f;
	Score = 0;

	InVehicle->CenterVehicle(); // every attempt starts from the same place
	if (InVehicle->IsRadarOn()) { InVehicle->TriggerAction(ETldmAction::Radar); } // or the radar step would be done already
	InVehicle->ShowMissionMarkers(Mission);
	InVehicle->SetMissionStep(0);
}

void FTldmMissionRun::Abort()
{
	if (ATldmExhibitActor* V = Vehicle.Get())
	{
		V->ClearMissionMarkers();
	}
	Vehicle.Reset();
	State = ETldmMissionState::Idle;
}

FString FTldmMissionRun::GetStepLabel() const
{
	if (!Mission.Steps.IsValidIndex(StepIndex))
	{
		return FString();
	}
	const FTldmMissionStep& Step = Mission.Steps[StepIndex];
	if (!Step.Label.IsEmpty())
	{
		return Step.Label;
	}
	if (Step.Type.Equals(TEXT("TakeOff"), ESearchCase::IgnoreCase)) { return TEXT("Take off"); }
	if (Step.Type.Equals(TEXT("Hover"), ESearchCase::IgnoreCase))   { return TEXT("Hover over the marker"); }
	if (Step.Type.Equals(TEXT("Land"), ESearchCase::IgnoreCase))    { return TEXT("Land on the marker"); }
	if (Step.Type.Equals(TEXT("Radar"), ESearchCase::IgnoreCase))   { return TEXT("Find the target with radar"); }
	return TEXT("Reach the marker");
}

float FTldmMissionRun::GetHoldProgress() const
{
	if (!Mission.Steps.IsValidIndex(StepIndex) || Mission.Steps[StepIndex].HoldSeconds <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp(HoldTime / Mission.Steps[StepIndex].HoldSeconds, 0.f, 1.f);
}

bool FTldmMissionRun::IsStepMet(const FTldmMissionStep& Step) const
{
	const ATldmExhibitActor* V = Vehicle.Get();
	if (!V)
	{
		return false;
	}
	const float Distance = static_cast<float>(FVector2D::Distance(V->GetSimPosition(), FVector2D(Step.Location.X, Step.Location.Y)));
	const bool bInside = Distance <= Step.Radius;

	if (Step.Type.Equals(TEXT("TakeOff"), ESearchCase::IgnoreCase))
	{
		return V->GetAltitude() >= (Step.MinAltitude > 0.f ? Step.MinAltitude : DefaultTakeOffAltitude);
	}
	if (Step.Type.Equals(TEXT("Hover"), ESearchCase::IgnoreCase))
	{
		return bInside && V->GetAltitude() >= (Step.MinAltitude > 0.f ? Step.MinAltitude : DefaultTakeOffAltitude);
	}
	if (Step.Type.Equals(TEXT("Land"), ESearchCase::IgnoreCase))
	{
		return bInside && V->IsOnGround() && V->GetSpeedFraction() <= RestSpeed;
	}
	if (Step.Type.Equals(TEXT("Radar"), ESearchCase::IgnoreCase))
	{
		return bInside && V->IsRadarOn();
	}
	// Reach
	return bInside && V->GetAltitude() >= Step.MinAltitude;
}

ETldmMissionEvent FTldmMissionRun::Tick(float DeltaSeconds)
{
	ATldmExhibitActor* V = Vehicle.Get();
	if (State != ETldmMissionState::Running || !V)
	{
		return ETldmMissionEvent::None;
	}

	Elapsed += DeltaSeconds;
	if (Elapsed >= Mission.TimeLimit)
	{
		State = ETldmMissionState::Failed;
		V->ClearMissionMarkers();
		return ETldmMissionEvent::Failed;
	}

	const FTldmMissionStep& Step = Mission.Steps[StepIndex];
	if (!IsStepMet(Step))
	{
		HoldTime = 0.f;
		return ETldmMissionEvent::None;
	}
	HoldTime += DeltaSeconds;
	if (HoldTime < Step.HoldSeconds)
	{
		return ETldmMissionEvent::None;
	}

	HoldTime = 0.f;
	++StepIndex;
	if (StepIndex < Mission.Steps.Num())
	{
		V->SetMissionStep(StepIndex);
		return ETldmMissionEvent::StepDone;
	}

	State = ETldmMissionState::Succeeded;
	const float TimeShare = GetTimeLeft() / FMath::Max(1.f, Mission.TimeLimit);
	Score = Mission.Points + FMath::RoundToInt(Mission.TimeBonus * TimeShare);
	V->ClearMissionMarkers();
	return ETldmMissionEvent::Succeeded;
}
