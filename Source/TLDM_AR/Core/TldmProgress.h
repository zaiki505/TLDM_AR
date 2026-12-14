#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/TldmTypes.h"
#include "TldmProgress.generated.h"

/** Saved progress for one exhibit. */
USTRUCT()
struct FTldmExhibitProgress
{
	GENERATED_BODY()

	/** Level 1 checklist finished: placed, resized, rotated and every hotspot read. Levels never lock. */
	UPROPERTY(SaveGame) bool bExploreDone = false;

	/** Level 1: hotspot indices the visitor has opened and read. (Name kept so older saves still load.) */
	UPROPERTY(SaveGame) TArray<int32> FoundHotspots;

	/**
	 * Level 2: best result for finding each part from memory. -1 = not tried, 0 = wrong first tap,
	 * > 0 = points earned for a right first tap.
	 */
	UPROPERTY(SaveGame) TArray<int32> FindPoints;

	/**
	 * Level 2: best result per hotspot index. -1 = not answered yet, 0 = answered wrong, > 0 = points earned.
	 * Only the best result counts, so replaying a question cannot farm points.
	 */
	UPROPERTY(SaveGame) TArray<int32> AnswerPoints;

	/** Level 3: best mission score. 0 = not completed yet. */
	UPROPERTY(SaveGame) int32 BestMissionScore = 0;

	/** Skin chosen by the visitor. Empty = the first skin. */
	UPROPERTY(SaveGame) FString SkinId;
};

/** The save file. Stored on the phone, so the app stays fully offline. */
UCLASS()
class TLDM_AR_API UTldmSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Raise when the layout changes in a way old saves cannot be read. */
	UPROPERTY(SaveGame) int32 Version = 1;

	/** Keyed by exhibit id from Exhibits.json. */
	UPROPERTY(SaveGame) TMap<FString, FTldmExhibitProgress> Exhibits;
};

/** What changed after the visitor earned points. */
struct FTldmPointsResult
{
	int32 PointsAwarded = 0;
	/** The vehicle's own points after the award. Each vehicle has its own pool. */
	int32 ExhibitPoints = 0;
	/** Skins of this vehicle that the new points unlocked, in order. */
	TArray<FTldmSkin> NewSkins;
};

/**
 * Level manager (CR-01): level progress, points and skins for every exhibit, saved on the device.
 * All three levels are open from the start; progress only guides the visitor and earns points.
 * Reset in the AR page never touches this. Progress is only cleared by "Reset progress" in About.
 */
UCLASS()
class TLDM_AR_API UTldmProgressSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// ---- Levels ---------------------------------------------------------------
	bool IsLevelUnlocked(const FTldmExhibit& Exhibit, ETldmARMode Level) const;
	bool IsExploreDone(const FString& ExhibitId) const;
	/** Returns true the first time the Level 1 checklist is finished. */
	bool MarkExploreDone(const FString& ExhibitId);

	// ---- Level 1: reading hotspots -------------------------------------------------
	bool IsHotspotRead(const FString& ExhibitId, int32 Index) const;
	/** Returns true if the visitor had not read this hotspot before. */
	bool MarkHotspotRead(const FString& ExhibitId, int32 Index);
	int32 GetReadCount(const FString& ExhibitId) const;

	// ---- Level 2: find the part, then answer its question ---------------------------
	/** -1 = not tried, 0 = wrong first tap, > 0 = points earned. */
	int32 GetFindPoints(const FString& ExhibitId, int32 Index) const;
	/** Records a find attempt. Points are only added when this beats the saved result for that part. */
	FTldmPointsResult RecordFind(const FTldmExhibit& Exhibit, int32 Index, bool bCorrect);
	/** -1 = not answered, 0 = answered wrong, > 0 = points earned. */
	int32 GetAnswerPoints(const FString& ExhibitId, int32 Index) const;
	int32 GetAnsweredCount(const FTldmExhibit& Exhibit) const;
	int32 GetCorrectCount(const FTldmExhibit& Exhibit) const;
	bool IsDiscoverComplete(const FTldmExhibit& Exhibit) const;
	/** Records an answer. Points are only added when this beats the saved result for that question. */
	FTldmPointsResult RecordAnswer(const FTldmExhibit& Exhibit, int32 Index, bool bCorrect);

	// ---- Level 3: missions --------------------------------------------------------
	int32 GetBestMissionScore(const FString& ExhibitId) const;
	/** Keeps the best score. PointsAwarded is the rise over the old best (0 if not beaten). */
	FTldmPointsResult RecordMission(const FString& ExhibitId, int32 Score);

	// ---- Points and skins --------------------------------------------------------
	// Each vehicle has its own points pool. A vehicle's skins unlock only from that vehicle's points.
	/** Sum over all vehicles. Shown on the profile page only; it unlocks nothing. */
	int32 GetTotalPoints() const;
	int32 GetExhibitPoints(const FString& ExhibitId) const;
	const TArray<FTldmSkin>& GetSkins() const;
	bool IsSkinUnlocked(const FString& ExhibitId, const FTldmSkin& Skin) const { return GetExhibitPoints(ExhibitId) >= Skin.Points; }
	int32 GetUnlockedSkinCount(const FString& ExhibitId) const;
	/** Selected skin for this exhibit, or the first skin. Null if Exhibits.json lists none. */
	const FTldmSkin* GetSelectedSkin(const FString& ExhibitId) const;
	/** Ignored if the skin is still locked. */
	bool SelectSkin(const FString& ExhibitId, const FString& SkinId);
	/** Next unlocked skin after the selected one, wrapping round. Null if only one is unlocked. */
	const FTldmSkin* GetNextUnlockedSkin(const FString& ExhibitId) const;
	/** Next locked skin of this vehicle, for "300 more points to unlock Gold". Null when all are unlocked. */
	const FTldmSkin* GetNextLockedSkin(const FString& ExhibitId) const;

	/** Clears every exhibit's progress (About > Reset progress). */
	void ResetAll();

	/** Bumped on every change, so pages can refresh cheaply in their tick. */
	int32 GetRevision() const { return Revision; }

private:
	FTldmExhibitProgress& Edit(const FString& ExhibitId);
	const FTldmExhibitProgress* Find(const FString& ExhibitId) const;
	FTldmPointsResult FinishAward(const FString& ExhibitId, int32 OldPoints, int32 Awarded);
	void Save();

	UPROPERTY() TObjectPtr<UTldmSaveGame> SaveData;
	int32 Revision = 0;
};
