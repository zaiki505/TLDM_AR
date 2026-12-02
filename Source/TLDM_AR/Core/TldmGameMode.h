#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TldmGameMode.generated.h"

/**
 * Wires up the pawn and controller, and builds the lighting rig at runtime.
 * The level itself stays empty, so there are no binary map edits to merge in Git.
 * Values marked Config are read from [/Script/TLDM_AR.TldmGameMode] in DefaultGame.ini.
 */
UCLASS(Config = Game)
class TLDM_AR_API ATldmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATldmGameMode();

	virtual void BeginPlay() override;

	UPROPERTY(Config, EditAnywhere, Category = "Lighting")
	float KeyLightIntensity = 3.f;

	UPROPERTY(Config, EditAnywhere, Category = "Lighting")
	float FillLightIntensity = 1.2f;

	UPROPERTY(Config, EditAnywhere, Category = "Performance")
	int32 TargetFPS = 30;

private:
	void SpawnLight(const FRotator& Rotation, float Intensity);
};
