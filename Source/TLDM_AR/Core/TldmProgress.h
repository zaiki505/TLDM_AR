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

	/** Level 1 finished: placed, resized and rotated once. Unlocks Level 2. */
	UPROPERTY(SaveGame) bool bExploreDone = false;

	/** Level 2: hotspot indices the visitor has revealed. */
	UPROPERTY(SaveGame) TArray<int32> FoundHotspots;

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
	int32 TotalPoints = 0;
	/** Skins that the new total unlocked, in order. */
	TArray<FTldmSkin> NewSkins;
};

/**
 * Level manager (CR-01): unlock state, points and skins for every exhibit, saved on the device.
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
	/** Returns true the first time, when Level 2 becomes unlocked. */
	bool MarkExploreDone(const FString& ExhibitId);

	// ---- Level 2: hotspots and questions ----------------------------------------
	bool IsHotspotFound(const FString& ExhibitId, int32 Index) const;
	/** Returns true if the hotspot was hidden until now. */
	bool MarkHotspotFound(const FString& ExhibitId, int32 Index);
	int32 GetFoundCount(const FString& ExhibitId) const;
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
	int32 GetTotalPoints() const;
	int32 GetExhibitPoints(const FString& ExhibitId) const;
	const TArray<FTldmSkin>& GetSkins() const;
	bool IsSkinUnlocked(const FTldmSkin& Skin) const { return GetTotalPoints() >= Skin.Points; }
	/** Selected skin for this exhibit, or the first skin. Null if Exhibits.json lists none. */
	const FTldmSkin* GetSelectedSkin(const FString& ExhibitId) const;
	/** Ignored if the skin is still locked. */
	bool SelectSkin(const FString& ExhibitId, const FString& SkinId);
	/** Next locked skin, for "300 more points to unlock Gold". Null when all are unlocked. */
	const FTldmSkin* GetNextLockedSkin() const;

	/** Clears every exhibit's progress (About > Reset progress). */
	void ResetAll();

	/** Bumped on every change, so pages can refresh cheaply in their tick. */
	int32 GetRevision() const { return Revision; }

private:
	FTldmExhibitProgress& Edit(const FString& ExhibitId);
	const FTldmExhibitProgress* Find(const FString& ExhibitId) const;
	FTldmPointsResult FinishAward(int32 OldTotal, int32 Awarded);
	void Save();

	UPROPERTY() TObjectPtr<UTldmSaveGame> SaveData;
	int32 Revision = 0;
};
