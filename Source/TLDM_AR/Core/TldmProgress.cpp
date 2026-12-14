#include "Core/TldmProgress.h"
#include "Core/TldmGameInstance.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogTldmProgress, Log, All);

namespace
{
	const TCHAR* SlotName = TEXT("TldmProgress");
	constexpr int32 UserIndex = 0;
}

void UTldmProgressSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
	{
		SaveData = Cast<UTldmSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex));
	}
	if (!SaveData)
	{
		SaveData = Cast<UTldmSaveGame>(UGameplayStatics::CreateSaveGameObject(UTldmSaveGame::StaticClass()));
	}
	UE_LOG(LogTldmProgress, Log, TEXT("Progress loaded: %d exhibits, %d points."), SaveData ? SaveData->Exhibits.Num() : 0, GetTotalPoints());
}

void UTldmProgressSubsystem::Save()
{
	++Revision;
	if (SaveData)
	{
		// Synchronous on purpose: the file is tiny, and the visitor may close the app straight after.
		UGameplayStatics::SaveGameToSlot(SaveData, SlotName, UserIndex);
	}
}

FTldmExhibitProgress& UTldmProgressSubsystem::Edit(const FString& ExhibitId)
{
	check(SaveData);
	return SaveData->Exhibits.FindOrAdd(ExhibitId);
}

const FTldmExhibitProgress* UTldmProgressSubsystem::Find(const FString& ExhibitId) const
{
	return SaveData ? SaveData->Exhibits.Find(ExhibitId) : nullptr;
}

// ---------------------------------------------------------------------------
// Levels
// ---------------------------------------------------------------------------

bool UTldmProgressSubsystem::IsLevelUnlocked(const FTldmExhibit& Exhibit, ETldmARMode Level) const
{
	switch (Level)
	{
	case ETldmARMode::Explore:  return true;
	case ETldmARMode::Operate:  return true; // Level 3 is open from the start.
	case ETldmARMode::Discover: return IsExploreDone(Exhibit.Id);
	}
	return false;
}

bool UTldmProgressSubsystem::IsExploreDone(const FString& ExhibitId) const
{
	const FTldmExhibitProgress* P = Find(ExhibitId);
	return P && P->bExploreDone;
}

bool UTldmProgressSubsystem::MarkExploreDone(const FString& ExhibitId)
{
	if (!SaveData || IsExploreDone(ExhibitId))
	{
		return false;
	}
	Edit(ExhibitId).bExploreDone = true;
	Save();
	return true;
}

// ---------------------------------------------------------------------------
// Level 2
// ---------------------------------------------------------------------------

bool UTldmProgressSubsystem::IsHotspotFound(const FString& ExhibitId, int32 Index) const
{
	const FTldmExhibitProgress* P = Find(ExhibitId);
	return P && P->FoundHotspots.Contains(Index);
}

bool UTldmProgressSubsystem::MarkHotspotFound(const FString& ExhibitId, int32 Index)
{
	if (!SaveData || Index < 0 || IsHotspotFound(ExhibitId, Index))
	{
		return false;
	}
	Edit(ExhibitId).FoundHotspots.Add(Index);
	Save();
	return true;
}

int32 UTldmProgressSubsystem::GetFoundCount(const FString& ExhibitId) const
{
	const FTldmExhibitProgress* P = Find(ExhibitId);
	return P ? P->FoundHotspots.Num() : 0;
}

int32 UTldmProgressSubsystem::GetAnswerPoints(const FString& ExhibitId, int32 Index) const
{
	const FTldmExhibitProgress* P = Find(ExhibitId);
	return (P && P->AnswerPoints.IsValidIndex(Index)) ? P->AnswerPoints[Index] : -1;
}

int32 UTldmProgressSubsystem::GetAnsweredCount(const FTldmExhibit& Exhibit) const
{
	int32 Count = 0;
	for (int32 i = 0; i < Exhibit.Hotspots.Num(); ++i)
	{
		if (Exhibit.Hotspots[i].Quiz.IsValid() && GetAnswerPoints(Exhibit.Id, i) >= 0)
		{
			++Count;
		}
	}
	return Count;
}

int32 UTldmProgressSubsystem::GetCorrectCount(const FTldmExhibit& Exhibit) const
{
	int32 Count = 0;
	for (int32 i = 0; i < Exhibit.Hotspots.Num(); ++i)
	{
		if (GetAnswerPoints(Exhibit.Id, i) > 0)
		{
			++Count;
		}
	}
	return Count;
}

bool UTldmProgressSubsystem::IsDiscoverComplete(const FTldmExhibit& Exhibit) const
{
	int32 Questions = 0;
	for (const FTldmHotspot& Spot : Exhibit.Hotspots)
	{
		Questions += Spot.Quiz.IsValid() ? 1 : 0;
	}
	return Questions > 0 && GetAnsweredCount(Exhibit) >= Questions;
}

FTldmPointsResult UTldmProgressSubsystem::RecordAnswer(const FTldmExhibit& Exhibit, int32 Index, bool bCorrect)
{
	const int32 OldTotal = GetTotalPoints();
	if (!SaveData || !Exhibit.Hotspots.IsValidIndex(Index))
	{
		return FinishAward(OldTotal, 0);
	}
	const int32 Earned = bCorrect ? FMath::Max(1, Exhibit.Hotspots[Index].Quiz.Points) : 0;
	FTldmExhibitProgress& P = Edit(Exhibit.Id);
	while (P.AnswerPoints.Num() <= Index)
	{
		P.AnswerPoints.Add(-1);
	}
	const int32 Old = P.AnswerPoints[Index];
	const int32 Awarded = FMath::Max(0, Earned - FMath::Max(0, Old));
	P.AnswerPoints[Index] = FMath::Max(Old, Earned);
	Save();
	return FinishAward(OldTotal, Awarded);
}

// ---------------------------------------------------------------------------
// Level 3
// ---------------------------------------------------------------------------

int32 UTldmProgressSubsystem::GetBestMissionScore(const FString& ExhibitId) const
{
	const FTldmExhibitProgress* P = Find(ExhibitId);
	return P ? P->BestMissionScore : 0;
}

FTldmPointsResult UTldmProgressSubsystem::RecordMission(const FString& ExhibitId, int32 Score)
{
	const int32 OldTotal = GetTotalPoints();
	if (!SaveData)
	{
		return FinishAward(OldTotal, 0);
	}
	FTldmExhibitProgress& P = Edit(ExhibitId);
	const int32 Awarded = FMath::Max(0, Score - P.BestMissionScore);
	if (Awarded > 0)
	{
		P.BestMissionScore = Score;
		Save();
	}
	return FinishAward(OldTotal, Awarded);
}

// ---------------------------------------------------------------------------
// Points and skins
// ---------------------------------------------------------------------------

int32 UTldmProgressSubsystem::GetExhibitPoints(const FString& ExhibitId) const
{
	const FTldmExhibitProgress* P = Find(ExhibitId);
	if (!P)
	{
		return 0;
	}
	int32 Sum = P->BestMissionScore;
	for (const int32 Points : P->AnswerPoints)
	{
		Sum += FMath::Max(0, Points);
	}
	return Sum;
}

int32 UTldmProgressSubsystem::GetTotalPoints() const
{
	int32 Sum = 0;
	if (SaveData)
	{
		for (const TPair<FString, FTldmExhibitProgress>& Pair : SaveData->Exhibits)
		{
			Sum += GetExhibitPoints(Pair.Key);
		}
	}
	return Sum;
}

const TArray<FTldmSkin>& UTldmProgressSubsystem::GetSkins() const
{
	static const TArray<FTldmSkin> Empty;
	const UTldmGameInstance* GI = Cast<UTldmGameInstance>(GetGameInstance());
	return GI ? GI->GetSkins() : Empty;
}

const FTldmSkin* UTldmProgressSubsystem::GetSelectedSkin(const FString& ExhibitId) const
{
	const TArray<FTldmSkin>& Skins = GetSkins();
	if (Skins.Num() == 0)
	{
		return nullptr;
	}
	if (const FTldmExhibitProgress* P = Find(ExhibitId))
	{
		for (const FTldmSkin& Skin : Skins)
		{
			// A skin can become locked again after "Reset progress", so check the points too.
			if (Skin.Id == P->SkinId && IsSkinUnlocked(Skin))
			{
				return &Skin;
			}
		}
	}
	return &Skins[0];
}

bool UTldmProgressSubsystem::SelectSkin(const FString& ExhibitId, const FString& SkinId)
{
	for (const FTldmSkin& Skin : GetSkins())
	{
		if (Skin.Id == SkinId && IsSkinUnlocked(Skin) && SaveData)
		{
			Edit(ExhibitId).SkinId = SkinId;
			Save();
			return true;
		}
	}
	return false;
}

const FTldmSkin* UTldmProgressSubsystem::GetNextLockedSkin() const
{
	const int32 Total = GetTotalPoints();
	const FTldmSkin* Next = nullptr;
	for (const FTldmSkin& Skin : GetSkins())
	{
		if (Skin.Points > Total && (!Next || Skin.Points < Next->Points))
		{
			Next = &Skin;
		}
	}
	return Next;
}

FTldmPointsResult UTldmProgressSubsystem::FinishAward(int32 OldTotal, int32 Awarded)
{
	FTldmPointsResult Result;
	Result.PointsAwarded = Awarded;
	Result.TotalPoints = GetTotalPoints();
	for (const FTldmSkin& Skin : GetSkins())
	{
		if (Skin.Points > OldTotal && Skin.Points <= Result.TotalPoints)
		{
			Result.NewSkins.Add(Skin);
		}
	}
	return Result;
}

void UTldmProgressSubsystem::ResetAll()
{
	if (SaveData)
	{
		SaveData->Exhibits.Reset();
		Save();
	}
}
