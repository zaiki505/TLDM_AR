#include "Core/TldmGameMode.h"
#include "Core/TldmARPawn.h"
#include "Core/TldmPlayerController.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"

ATldmGameMode::ATldmGameMode()
{
	DefaultPawnClass = ATldmARPawn::StaticClass();
	PlayerControllerClass = ATldmPlayerController::StaticClass();
}

void ATldmGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Key light from above and in front, soft fill from the opposite side.
	// Shadows stay off: dynamic shadows are expensive on mobile and the
	// exhibit uses a dark display base as its contact shadow instead.
	SpawnLight(FRotator(-50.f, 35.f, 0.f), KeyLightIntensity);
	SpawnLight(FRotator(-25.f, -145.f, 0.f), FillLightIntensity);

	// Proposal target: stable 30 FPS. Capping also keeps the phone cooler.
	if (IConsoleVariable* MaxFps = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
	{
		MaxFps->Set(static_cast<float>(TargetFPS), ECVF_SetByCode);
	}
}

void ATldmGameMode::SpawnLight(const FRotator& Rotation, float Intensity)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FTransform SpawnTransform(Rotation, FVector(0.f, 0.f, 500.f));
	ADirectionalLight* Light = World->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), SpawnTransform);
	if (!Light)
	{
		return;
	}

	// Mobility must be set before the component registers.
	// A light spawned at runtime has no baked lighting, so it has to be Movable.
	if (UDirectionalLightComponent* Comp = Cast<UDirectionalLightComponent>(Light->GetLightComponent()))
	{
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetIntensity(Intensity);
		Comp->SetCastShadows(false);
	}
	Light->FinishSpawning(SpawnTransform);
}
