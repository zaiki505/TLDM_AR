#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Interfaces/IHttpRequest.h"
#include "Core/TldmTypes.h"
#include "TldmGameInstance.generated.h"

/**
 * App-wide state that outlives individual pages:
 *   - the exhibit catalogue (Content/Data/Exhibits.json)
 *   - UI icons (Content/UI/Icons/<name>.png, loaded at runtime)
 *   - saved settings: dark mode, automatic update check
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
	TMap<FString, TObjectPtr<UTexture2D>> IconCache;

	bool bDarkMode = false;
	bool bAutoUpdate = true;

	ETldmUpdateState UpdateState = ETldmUpdateState::Idle;
	FString LatestVersion;
	FString DownloadUrl;
	FString UpdateMessage;
	int32 UpdateRevision = 0;
};
