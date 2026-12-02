#pragma once

#include "CoreMinimal.h"
#include "TldmTypes.generated.h"

/** Which full-screen page the app is showing. ScriptName avoids a Python name clash with UTldmScreen. */
UENUM(BlueprintType, meta = (ScriptName = "TldmScreenId"))
enum class ETldmScreen : uint8
{
	Splash,
	Home,
	Collection,
	Detail,
	About,
	AR
};

/**
 * The two AR page modes.
 * Explore: inspect the model (rotate, resize, lift, info pins, animations).
 * Operate: drive the vehicle (throttle, helm, mechanical triggers).
 */
UENUM(BlueprintType)
enum class ETldmARMode : uint8
{
	Explore,
	Operate
};

/** Simplified tracking state shown in the HUD badge. */
UENUM(BlueprintType)
enum class ETldmTracking : uint8
{
	NotStarted,
	Initializing,
	Scanning,
	Locked,
	Limited,
	Unsupported
};

/** How a page enters and leaves the screen. Auto picks one from where you are going. */
UENUM(BlueprintType)
enum class ETldmTransition : uint8
{
	Auto,
	None,
	Fade,
	Rise,          // between tab pages
	SlideForward,  // deeper into the app (Collection -> Detail)
	SlideBack      // back out (Detail -> Collection)
};

/** Which placeholder model, animation set and flight behaviour an exhibit uses. */
UENUM(BlueprintType)
enum class ETldmModelKind : uint8
{
	Ship,
	Helicopter,
	Plane
};

/**
 * Animation triggers an exhibit can run. Labels depend on the vehicle:
 * Rotor is "rotor" on a helicopter and "engines" on a plane; Patrol is a circuit flight for aircraft.
 */
UENUM(BlueprintType)
enum class ETldmAction : uint8
{
	Rotor,
	TakeOff,
	Radar,
	Sonar,
	Patrol,
	Flaps
};

/** Result of the GitHub release check. */
UENUM(BlueprintType)
enum class ETldmUpdateState : uint8
{
	Idle,
	Checking,
	UpToDate,
	Available,
	Failed
};

/** One clickable point of interest on a model. Also used for the Components accordion. */
USTRUCT(BlueprintType)
struct FTldmHotspot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hotspot")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hotspot")
	FString Body;

	/** Position in model space, in centimetres. X = nose, Y = right, Z = up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hotspot")
	FVector Offset = FVector::ZeroVector;
};

/** One museum exhibit. Loaded from Content/Data/Exhibits.json. */
USTRUCT(BlueprintType)
struct FTldmExhibit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") FString ShortName;
	/** "Ships" or "Aviation". Drives the collection filter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") FString Category;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") FString Era;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") FString Role;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") FString Summary;

	/** "Ship", "Helicopter" or "Plane". Decides the placeholder model, animations and simulation feel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FString ModelKind;
	/** "Patrol", "Wasp", "Lynx" or "TwinPioneer". Picks a placeholder variant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FString Variant;

	/** Optional. Your own static mesh, e.g. /Game/Models/SM_Wasp.SM_Wasp. Empty = placeholder shapes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FString MeshPath;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") float MeshScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FVector MeshOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FRotator MeshRotation = FRotator::ZeroRotator;

	/** Optional. A separate rotor mesh that spins, e.g. /Game/Models/SM_Wasp_Rotor.SM_Wasp_Rotor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FString RotorMeshPath;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FVector RotorOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") TArray<FTldmHotspot> Hotspots;

	ETldmModelKind GetKind() const
	{
		if (ModelKind.Equals(TEXT("Ship"), ESearchCase::IgnoreCase)) { return ETldmModelKind::Ship; }
		if (ModelKind.Equals(TEXT("Plane"), ESearchCase::IgnoreCase)) { return ETldmModelKind::Plane; }
		return ETldmModelKind::Helicopter;
	}
	bool IsShip() const { return GetKind() == ETldmModelKind::Ship; }
	bool IsPlane() const { return GetKind() == ETldmModelKind::Plane; }
	const FString& GetShortName() const { return ShortName.IsEmpty() ? Name : ShortName; }
};

/** Root object of Exhibits.json. */
USTRUCT()
struct FTldmExhibitList
{
	GENERATED_BODY()

	UPROPERTY() TArray<FTldmExhibit> Exhibits;
};
