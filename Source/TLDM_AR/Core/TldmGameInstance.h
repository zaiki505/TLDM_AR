#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Interfaces/IHttpRequest.h"
#include "Core/TldmTypes.h"

class USoundBase;
class UAudioComponent;
#include "TldmGameInstance.generated.h"

/**
 * App-wide state that outlives individual pages:
 *   - the exhibit catalogue (Content/Data/Exhibits.json)
 *   - UI icons (Content/UI/Icons/<name>.png, loaded at runtime)
 *   - saved settings: dark mode, automatic update check, sound
 *   - audio cues and ambient music (team files in Content/Audio)
 *   - the GitHub release check used for updates
 */
UCLASS()
class TLDM_AR_API UTldmGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	// ---- Exhibits ------------------------------------------------------------
	const TArray<FTldmExhibit>& GetExhibits() const { return Exhibits; }
	const FTldmExhibit* GetExhibit(int32 Index) const { return Exhibits.IsValidIndex(Index) ? &Exhibits[Index] : nullptr; }
	/** First ship in the list. Shown on the Home hero card. */
	int32 GetFeaturedIndex() const;

	/** Skin options from Exhibits.json, in unlock order. */
	const TArray<FTldmSkin>& GetSkins() const { return Skins; }

	// ---- Audio -----------------------------------------------------------------
	/** Plays a short cue from /Game/Audio. Does nothing if the team has not added that file yet. */
	void PlaySound(ETldmSound Sound);
	/** Starts the looping ambient music (/Game/Audio/MUS_Ambient) if sound is on. */
	void StartMusic();
	void StopMusic();
	/** A sound from /Game/Audio by asset name, cached. Null if the file is missing. */
	USoundBase* LoadSound(const TCHAR* AssetName);
	bool IsSoundEnabled() const { return bSoundEnabled; }
	void SetSoundEnabled(bool bEnable);
	/** Slider position of a volume group, 0..1. */
	float GetVolume(ETldmVolume Group) const { return Volumes[static_cast<int32>(Group)]; }
	/** Applies at once. Pass bSave = false while the finger is still moving, so the file is written only at the end. */
	void SetVolume(ETldmVolume Group, float Value, bool bSave);
	/** What the slider position means as a sound multiplier. 0 at the left end. */
	float GetVolumeGain(ETldmVolume Group) const;
	/** Plays a short example, so the visitor can judge a slider. The music needs none, because it is already playing. */
	void PreviewVolume(ETldmVolume Group);

	// ---- Icons ---------------------------------------------------------------
	/** White UI icon loaded from Content/UI/Icons/<Name>.png and cached. Null if the file is missing. */
	UTexture2D* GetIcon(const FString& Name);

	// ---- Settings (saved in GameUserSettings.ini) ------------------------------
	bool IsDarkMode() const { return bDarkMode; }
	void SetDarkMode(bool bEnable);
	bool IsAutoUpdateEnabled() const { return bAutoUpdate; }
	void SetAutoUpdateEnabled(bool bEnable);

	// ---- Updates -------------------------------------------------------------
	/** Asks GitHub for the latest release of TLDM_UPDATE_REPO and compares it with TLDM_APP_VERSION. */
	void CheckForUpdates();
	ETldmUpdateState GetUpdateState() const { return UpdateState; }
	const FString& GetLatestVersion() const { return LatestVersion; }
	const FString& GetUpdateMessage() const { return UpdateMessage; }
	/** Opens the APK download (or the release page if no APK is attached) in the browser. */
	void OpenUpdateDownload() const;
	/** Bumped on every update state change, so pages can refresh cheaply in their tick. */
	int32 GetUpdateRevision() const { return UpdateRevision; }
	static FString GetAppVersion();

	bool bUpdateBannerDismissed = false;

private:
	bool ParseJson(const FString& Json);
	void LoadSettings();
	void SaveSettings() const;
	void HandleReleaseResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully);
	/** Fallback when the API refuses (rate limit): read the tag from the public release page instead. */
	void CheckViaReleasePage();
	void HandleReleasePageResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully);
	/** Shared ending of both checks: compare the tag with this build and set the state. */
	void FinishCheck(FString Tag, const FString& Url);
	void SetUpdateState(ETldmUpdateState NewState, const FString& Message);
	static bool IsVersionNewer(const FString& Candidate, const FString& Current);

	UPROPERTY()
	TArray<FTldmExhibit> Exhibits;

	UPROPERTY()
	TArray<FTldmSkin> Skins;

	UPROPERTY()
	TMap<FString, TObjectPtr<UTexture2D>> IconCache;

	/** Loaded sounds by asset name. Misses are cached as null so a missing file is reported once. */
	UPROPERTY()
	TMap<FString, TObjectPtr<USoundBase>> SoundCache;

	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicComponent;

	/** The engine example played by PreviewVolume. */
	UPROPERTY()
	TObjectPtr<UAudioComponent> PreviewComponent;

	bool bSoundEnabled = true;
	/** Slider positions by ETldmVolume. These defaults give the loudness the sounds were mixed for. */
	float Volumes[static_cast<int32>(ETldmVolume::Count)] = { 0.7f, 0.7f, 0.9f };

	bool bDarkMode = false;
	bool bAutoUpdate = true;

	ETldmUpdateState UpdateState = ETldmUpdateState::Idle;
	FString LatestVersion;
	FString DownloadUrl;
	FString UpdateMessage;
	int32 UpdateRevision = 0;
};
