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
 * The three AR page modes. Each one is a game level (CR-01, v1.3.0).
 * All three are open from the start.
 * Explore  (Level 1): learn and explore. Place, resize and turn the model left and right; brass pins are visible, tap to read.
 * Discover (Level 2): pins are hidden. The app names a part; the visitor taps it from memory, then answers its question.
 * Operate  (Level 3, shown as "Command"): drive the vehicle, with an optional timed mission.
 */
UENUM(BlueprintType)
enum class ETldmARMode : uint8
{
	Explore,
	Discover,
	Operate
};

/** Short audio cues, loaded from /Game/Audio (see docs/AUDIO.md). */
UENUM(BlueprintType)
enum class ETldmSound : uint8
{
	Success,   // correct answer, checkpoint reached, mission complete
	Failure,   // wrong answer, mission time out
	Unlock,    // level unlocked, new skin unlocked
	Reveal,    // hidden hotspot found
	Sonar      // the patrol vessel's sonar ping
};

/** Sounds that share one volume slider in Settings. */
enum class ETldmVolume : uint8
{
	Music,     // ambient music
	Vehicles,  // engines, rotor and sonar
	Effects,   // cues for answers, pins, missions and unlocks
	Count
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
	SlideBack,     // back out (Detail -> Collection)
	PushForward,   // to a tab on the right: both pages move together, side by side
	PushBack       // to a tab on the left
};

/** Sub pages of the About tab. Main lists the categories; each category opens its own page. */
enum class ETldmAboutPage : uint8
{
	Main,
	Profile,
	Guide,
	Settings,
	Team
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

/** Multiple-choice question attached to a hotspot (Level 2). */
USTRUCT(BlueprintType)
struct FTldmQuiz
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quiz")
	FString Question;

	/** Two to four answers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quiz")
	TArray<FString> Choices;

	/** Index of the correct answer in Choices, counted from 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quiz")
	int32 Answer = 0;

	/** Points for a correct answer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quiz")
	int32 Points = 100;

	/** Level 2: points for tapping the right part on the first try, before the question. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quiz")
	int32 FindPoints = 50;

	bool IsValid() const { return !Question.IsEmpty() && Choices.Num() >= 2 && Choices.IsValidIndex(Answer); }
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

	/**
	 * Part animation played when the hotspot is opened in Explore or found in Discover:
	 * "Rotor", "Radar", "Sonar", "Flaps", "Gun", "Lift" or "Pulse" (default, a glow on the pin).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hotspot")
	FString Animation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hotspot")
	FTldmQuiz Quiz;
};

/**
 * One step of a Level 3 mission. Positions are in model space (cm at table scale),
 * relative to where the vehicle starts. X = ahead of the start, Y = right, Z = marker height.
 *
 * Types:
 *   Reach    pass within Radius of Location. With MinAltitude > 0 the vehicle must be flying (aerial marker).
 *   TakeOff  climb above MinAltitude (default 15 cm).
 *   Hover    stay airborne within Radius of Location for HoldSeconds.
 *   Land     come to rest on the ground within Radius of Location.
 *   Radar    radar switched on, within Radius of Location (the target ship).
 */
USTRUCT(BlueprintType)
struct FTldmMissionStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") FString Type = TEXT("Reach");
	/** Short instruction for the HUD, e.g. "Pass buoy 2". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") FString Label;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") float Radius = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") float MinAltitude = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") float HoldSeconds = 0.f;
};

/** Level 3 mission for one exhibit. */
USTRUCT(BlueprintType)
struct FTldmMission
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") FString Title;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") FString Goal;
	/** Seconds allowed. Tune after visitor testing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") float TimeLimit = 120.f;
	/** Points for finishing in time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") int32 Points = 300;
	/** Extra points, scaled by the share of time left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") int32 TimeBonus = 200;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission") TArray<FTldmMissionStep> Steps;

	bool IsValid() const { return Steps.Num() > 0 && TimeLimit > 0.f; }
	int32 GetMaxScore() const { return Points + TimeBonus; }
};

/**
 * A colour scheme unlocked by a vehicle's own points (Level 2 finds and answers plus its Level 3 mission).
 * Placeholder models are recoloured with Primary and Secondary.
 * Blender models use Materials[exhibit id] if set, otherwise the skin parameters of M_TldmVehicle.
 */
USTRUCT(BlueprintType)
struct FTldmSkin
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin") FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin") FString Name;
	/** Points this vehicle needs. The first skin should need 0 so every visitor has one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin") int32 Points = 0;
	/** Hex colours such as "#5A6470". Empty keeps the model's own colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin") FString Primary;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin") FString Secondary;
	/** 0 to 1. At 1 the two colours form a camouflage pattern on Blender models. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin") float Camouflage = 0.f;
	/** 0 to 1. How metallic the paint looks on Blender models. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin") float Metallic = 0.f;
	/** Optional material per exhibit id for Blender models, e.g. "westland-wasp": "/Game/Models/MI_Wasp_Gold.MI_Wasp_Gold". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin") TMap<FString, FString> Materials;

	static bool ParseHex(const FString& Hex, FLinearColor& Out)
	{
		if (Hex.IsEmpty())
		{
			return false;
		}
		Out = FLinearColor(FColor::FromHex(Hex));
		return true;
	}
	bool GetPrimary(FLinearColor& Out) const { return ParseHex(Primary, Out); }
	bool GetSecondary(FLinearColor& Out) const { return ParseHex(Secondary, Out); }
};

/** A separate mesh that the app turns around its own origin. */
USTRUCT(BlueprintType)
struct FTldmModelPart
{
	GENERATED_BODY()

	/** "Rotor", "TailRotor", "Propeller", "Flaps", "Radar" or "Gun". Decides how it moves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FString Role;
	/** For example /Game/Models/SM_Wasp_Rotor.SM_Wasp_Rotor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FString MeshPath;
	/** Where the part turns, in the main mesh's own centimetres (before meshScale and meshOffset). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FVector Pivot = FVector::ZeroVector;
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

	/** Planes only. How far the nose points up while the aircraft rests on its tail wheel, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") float GroundPitch = 4.f;
	/** Planes only. Where the main wheels touch the ground, in table-size centimetres in front of the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") float GroundWheelX = 0.f;

	/** Parts that move on their own, such as rotors, propellers, flaps, the radar and the gun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TArray<FTldmModelPart> MovingParts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") TArray<FTldmHotspot> Hotspots;

	/** Level 3 mission. Without one, Command is free driving only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exhibit") FTldmMission Mission;

	ETldmModelKind GetKind() const
	{
		if (ModelKind.Equals(TEXT("Ship"), ESearchCase::IgnoreCase)) { return ETldmModelKind::Ship; }
		if (ModelKind.Equals(TEXT("Plane"), ESearchCase::IgnoreCase)) { return ETldmModelKind::Plane; }
		return ETldmModelKind::Helicopter;
	}
	bool IsShip() const { return GetKind() == ETldmModelKind::Ship; }
	bool IsPlane() const { return GetKind() == ETldmModelKind::Plane; }
	/** The everyday word for it, for sentences such as "Place the ship". */
	const TCHAR* GetWord() const
	{
		return IsShip() ? TEXT("ship") : IsPlane() ? TEXT("aeroplane") : TEXT("helicopter");
	}
	const FString& GetShortName() const { return ShortName.IsEmpty() ? Name : ShortName; }
};

/** Root object of Exhibits.json. */
USTRUCT()
struct FTldmExhibitList
{
	GENERATED_BODY()

	UPROPERTY() TArray<FTldmExhibit> Exhibits;

	/** Skin options offered on every exhibit, each unlocked by that exhibit's own points. */
	UPROPERTY() TArray<FTldmSkin> Skins;
};
