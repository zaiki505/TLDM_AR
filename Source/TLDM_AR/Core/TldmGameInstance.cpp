#include "Core/TldmGameInstance.h"
#include "Core/TldmDefaultExhibits.h"
#include "Core/TldmVersion.h"
#include "AR/TldmColors.h"
#include "JsonObjectConverter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "HAL/PlatformProcess.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogTldmData, Log, All);

namespace
{
	const TCHAR* SettingsSection = TEXT("TLDM");
}

void UTldmGameInstance::Init()
{
	Super::Init();

	LoadSettings();
	TldmColors::SetDark(bDarkMode);

	const FString FilePath = FPaths::ProjectContentDir() / TEXT("Data/Exhibits.json");
	FString Json;
	if (FFileHelper::LoadFileToString(Json, *FilePath) && ParseJson(Json))
	{
		UE_LOG(LogTldmData, Log, TEXT("Loaded %d exhibits from %s"), Exhibits.Num(), *FilePath);
		return;
	}

	// The file is missing or broken. Fall back to the copy compiled into the binary
	// so the app never starts with an empty catalogue.
	UE_LOG(LogTldmData, Warning, TEXT("Could not read %s. Using the built-in exhibit data."), *FilePath);
	ParseJson(FString(UTF8_TO_TCHAR(TldmDefaultExhibitsJson)));
}

bool UTldmGameInstance::ParseJson(const FString& Json)
{
	FTldmExhibitList List;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &List, 0, 0) || List.Exhibits.Num() == 0)
	{
		return false;
	}
	Exhibits = MoveTemp(List.Exhibits);
	Skins = MoveTemp(List.Skins);
	// Cheapest first, so lists and "next unlock" read in order.
	Skins.StableSort([](const FTldmSkin& A, const FTldmSkin& B) { return A.Points < B.Points; });
	return true;
}

int32 UTldmGameInstance::GetFeaturedIndex() const
{
	for (int32 i = 0; i < Exhibits.Num(); ++i)
	{
		if (Exhibits[i].IsShip())
		{
			return i;
		}
	}
	return Exhibits.Num() > 0 ? 0 : INDEX_NONE;
}

UTexture2D* UTldmGameInstance::GetIcon(const FString& Name)
{
	if (const TObjectPtr<UTexture2D>* Found = IconCache.Find(Name))
	{
		return *Found;
	}

	UTexture2D* Texture = nullptr;
	TArray<uint8> Bytes;
	const FString Path = FPaths::ProjectContentDir() / TEXT("UI/Icons") / (Name + TEXT(".png"));
	if (FFileHelper::LoadFileToArray(Bytes, *Path))
	{
		Texture = FImageUtils::ImportBufferAsTexture2D(Bytes);
	}
	if (!Texture)
	{
		UE_LOG(LogTldmData, Warning, TEXT("Icon not found or unreadable: %s"), *Path);
	}
	// Cache misses too, so a missing file is only reported once.
	IconCache.Add(Name, Texture);
	return Texture;
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

namespace
{
	// By ETldmVolume: names in the settings file, and the loudest each slider goes.
	const TCHAR* const VolumeKeys[] = { TEXT("VolumeMusic"), TEXT("VolumeVehicles"), TEXT("VolumeEffects") };
	constexpr float VolumeMax[] = { 0.8f, 1.f, 1.f }; // the files are already as loud as they can be (see louder in make_sounds.py): more than 1 would distort
	static_assert(UE_ARRAY_COUNT(VolumeKeys) == static_cast<int32>(ETldmVolume::Count), "One key per volume group");
	static_assert(UE_ARRAY_COUNT(VolumeMax) == static_cast<int32>(ETldmVolume::Count), "One maximum per volume group");
}

void UTldmGameInstance::LoadSettings()
{
	if (GConfig)
	{
		GConfig->GetBool(SettingsSection, TEXT("DarkMode"), bDarkMode, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("AutoUpdate"), bAutoUpdate, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("Sound"), bSoundEnabled, GGameUserSettingsIni);
		for (int32 i = 0; i < static_cast<int32>(ETldmVolume::Count); ++i)
		{
			GConfig->GetFloat(SettingsSection, VolumeKeys[i], Volumes[i], GGameUserSettingsIni);
			Volumes[i] = FMath::Clamp(Volumes[i], 0.f, 1.f);
		}
	}
}

void UTldmGameInstance::SaveSettings() const
{
	if (GConfig)
	{
		GConfig->SetBool(SettingsSection, TEXT("DarkMode"), bDarkMode, GGameUserSettingsIni);
		GConfig->SetBool(SettingsSection, TEXT("AutoUpdate"), bAutoUpdate, GGameUserSettingsIni);
		GConfig->SetBool(SettingsSection, TEXT("Sound"), bSoundEnabled, GGameUserSettingsIni);
		for (int32 i = 0; i < static_cast<int32>(ETldmVolume::Count); ++i)
		{
			GConfig->SetFloat(SettingsSection, VolumeKeys[i], Volumes[i], GGameUserSettingsIni);
		}
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void UTldmGameInstance::SetDarkMode(bool bEnable)
{
	bDarkMode = bEnable;
	TldmColors::SetDark(bEnable);
	SaveSettings();
}

void UTldmGameInstance::SetAutoUpdateEnabled(bool bEnable)
{
	bAutoUpdate = bEnable;
	SaveSettings();
}

// ---------------------------------------------------------------------------
// Audio
// ---------------------------------------------------------------------------

USoundBase* UTldmGameInstance::LoadSound(const TCHAR* AssetName)
{
	if (const TObjectPtr<USoundBase>* Found = SoundCache.Find(AssetName))
	{
		return *Found;
	}
	// Fixed names under /Game/Audio, so the team only has to import files with the right names.
	const FString Path = FString::Printf(TEXT("/Game/Audio/%s.%s"), AssetName, AssetName);
	USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Sound)
	{
		UE_LOG(LogTldmData, Log, TEXT("Sound not added yet: %s (see docs/AUDIO.md)"), *Path);
	}
	SoundCache.Add(AssetName, Sound);
	return Sound;
}

void UTldmGameInstance::PlaySound(ETldmSound Sound)
{
	if (!bSoundEnabled)
	{
		return;
	}
	const TCHAR* Name = nullptr;
	switch (Sound)
	{
	case ETldmSound::Success: Name = TEXT("SFX_Success"); break;
	case ETldmSound::Failure: Name = TEXT("SFX_Failure"); break;
	case ETldmSound::Unlock:  Name = TEXT("SFX_Unlock"); break;
	case ETldmSound::Reveal:  Name = TEXT("SFX_Reveal"); break;
	case ETldmSound::Sonar:   Name = TEXT("SFX_Sonar"); break;
	}
	if (USoundBase* Asset = Name ? LoadSound(Name) : nullptr)
	{
		// The sonar belongs to the ship, so it follows the vehicle slider.
		const float Gain = GetVolumeGain(Sound == ETldmSound::Sonar ? ETldmVolume::Vehicles : ETldmVolume::Effects);
		if (Gain > 0.f)
		{
			UGameplayStatics::PlaySound2D(this, Asset, Gain);
		}
	}
}

void UTldmGameInstance::StartMusic()
{
	const float Gain = GetVolumeGain(ETldmVolume::Music);
	if (!bSoundEnabled || Gain <= 0.f || (MusicComponent && MusicComponent->IsPlaying()))
	{
		return;
	}
	USoundBase* Music = LoadSound(TEXT("MUS_Ambient"));
	if (!Music)
	{
		return;
	}
	// Quiet bed under the cues. Looping is set on the imported sound asset (see docs/AUDIO.md).
	MusicComponent = UGameplayStatics::SpawnSound2D(this, Music, Gain, 1.f, 0.f, nullptr, true, false);
}

void UTldmGameInstance::StopMusic()
{
	if (MusicComponent)
	{
		MusicComponent->FadeOut(0.5f, 0.f);
		MusicComponent = nullptr;
	}
}

void UTldmGameInstance::SetSoundEnabled(bool bEnable)
{
	bSoundEnabled = bEnable;
	SaveSettings();
	if (bEnable)
	{
		StartMusic();
	}
	else
	{
		StopMusic();
		if (PreviewComponent)
		{
			PreviewComponent->Stop();
			PreviewComponent = nullptr;
		}
	}
}

float UTldmGameInstance::GetVolumeGain(ETldmVolume Group) const
{
	// Squared, because loudness is heard that way: the middle of the slider then sounds like about half.
	const float Value = GetVolume(Group);
	return Value * Value * VolumeMax[static_cast<int32>(Group)];
}

void UTldmGameInstance::SetVolume(ETldmVolume Group, float Value, bool bSave)
{
	Volumes[static_cast<int32>(Group)] = FMath::Clamp(Value, 0.f, 1.f);
	if (Group == ETldmVolume::Music)
	{
		const float Gain = GetVolumeGain(Group);
		if (Gain <= 0.f)
		{
			StopMusic();
		}
		else if (MusicComponent && MusicComponent->IsPlaying())
		{
			MusicComponent->SetVolumeMultiplier(Gain);
		}
		else
		{
			StartMusic();
		}
	}
	if (bSave)
	{
		SaveSettings();
	}
}

void UTldmGameInstance::PreviewVolume(ETldmVolume Group)
{
	if (Group == ETldmVolume::Effects)
	{
		PlaySound(ETldmSound::Success);
	}
	else if (Group == ETldmVolume::Vehicles)
	{
		if (PreviewComponent)
		{
			PreviewComponent->Stop();
			PreviewComponent = nullptr;
		}
		const float Gain = GetVolumeGain(Group);
		USoundBase* Engine = (bSoundEnabled && Gain > 0.f) ? LoadSound(TEXT("ENG_Ship")) : nullptr;
		if (Engine)
		{
			// As loud as the engine at full throttle, fading out by itself.
			PreviewComponent = UGameplayStatics::SpawnSound2D(this, Engine, Gain);
			if (PreviewComponent)
			{
				PreviewComponent->FadeOut(2.f, 0.f);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Updates
// ---------------------------------------------------------------------------

FString UTldmGameInstance::GetAppVersion()
{
	return TLDM_APP_VERSION;
}

void UTldmGameInstance::SetUpdateState(ETldmUpdateState NewState, const FString& Message)
{
	UpdateState = NewState;
	UpdateMessage = Message;
	++UpdateRevision;
}

void UTldmGameInstance::CheckForUpdates()
{
	if (UpdateState == ETldmUpdateState::Checking)
	{
		return;
	}
	SetUpdateState(ETldmUpdateState::Checking, TEXT("Checking for updates..."));

	// GitHub's REST API: latest published (non-draft, non-prerelease) release.
	const FString Url = FString::Printf(TEXT("https://api.github.com/repos/%s/releases/latest"), TLDM_UPDATE_REPO);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/vnd.github+json"));
	Request->SetHeader(TEXT("User-Agent"), TEXT("TLDM-AR-App")); // GitHub rejects requests without one.
	Request->SetTimeout(15.f);
	Request->OnProcessRequestComplete().BindUObject(this, &UTldmGameInstance::HandleReleaseResponse);
	Request->ProcessRequest();
}

void UTldmGameInstance::HandleReleaseResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully)
{
	if (!bConnectedSuccessfully || !Response.IsValid())
	{
		SetUpdateState(ETldmUpdateState::Failed, TEXT("Could not reach GitHub. Check your internet connection."));
		return;
	}
	if (Response->GetResponseCode() == 404)
	{
		// GitHub answers 404 both when nothing is published and when the repository is private:
		// the app has no GitHub login, so a private repository looks empty to it.
		SetUpdateState(ETldmUpdateState::UpToDate, TEXT("No public release found on GitHub."));
		return;
	}
	if (Response->GetResponseCode() == 403 || Response->GetResponseCode() == 429)
	{
		// The API allows 60 checks per hour per network address, shared by every phone and PC on the
		// same Wi-Fi. The normal web page has no such limit, so read the version from there instead.
		CheckViaReleasePage();
		return;
	}
	if (Response->GetResponseCode() != 200)
	{
		SetUpdateState(ETldmUpdateState::Failed, FString::Printf(TEXT("GitHub answered with error %d."), Response->GetResponseCode()));
		return;
	}

	TSharedPtr<FJsonObject> Release;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Release) || !Release.IsValid())
	{
		SetUpdateState(ETldmUpdateState::Failed, TEXT("Could not read the release information."));
		return;
	}

	// Prefer a direct APK link; fall back to the release page.
	FString Url = Release->GetStringField(TEXT("html_url"));
	const TArray<TSharedPtr<FJsonValue>>* Assets = nullptr;
	if (Release->TryGetArrayField(TEXT("assets"), Assets) && Assets)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Assets)
		{
			const TSharedPtr<FJsonObject>* Asset = nullptr;
			if (Value.IsValid() && Value->TryGetObject(Asset) && Asset && (*Asset)->GetStringField(TEXT("name")).EndsWith(TEXT(".apk")))
			{
				Url = (*Asset)->GetStringField(TEXT("browser_download_url"));
				break;
			}
		}
	}
	FinishCheck(Release->GetStringField(TEXT("tag_name")), Url);
}

void UTldmGameInstance::CheckViaReleasePage()
{
	// github.com/<repo>/releases/latest redirects to /releases/tag/<tag>; the HTTP module follows it.
	const FString Url = FString::Printf(TEXT("https://github.com/%s/releases/latest"), TLDM_UPDATE_REPO);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("User-Agent"), TEXT("TLDM-AR-App"));
	Request->SetTimeout(15.f);
	Request->OnProcessRequestComplete().BindUObject(this, &UTldmGameInstance::HandleReleasePageResponse);
	Request->ProcessRequest();
}

void UTldmGameInstance::HandleReleasePageResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully)
{
	if (!bConnectedSuccessfully || !Response.IsValid())
	{
		SetUpdateState(ETldmUpdateState::Failed, TEXT("Could not reach GitHub. Check your internet connection."));
		return;
	}
	if (Response->GetResponseCode() == 404)
	{
		SetUpdateState(ETldmUpdateState::UpToDate, TEXT("No public release found on GitHub."));
		return;
	}
	if (Response->GetResponseCode() != 200)
	{
		SetUpdateState(ETldmUpdateState::Failed, FString::Printf(TEXT("GitHub answered with error %d. Try again later."), Response->GetResponseCode()));
		return;
	}

	// The release page links to itself as .../<repo>/releases/tag/<tag>. With no release published,
	// GitHub shows the empty releases list instead, which has no such link.
	const FString Page = Response->GetContentAsString();
	const FString Marker = FString::Printf(TEXT("%s/releases/tag/"), TLDM_UPDATE_REPO);
	const int32 Start = Page.Find(Marker, ESearchCase::IgnoreCase);
	if (Start == INDEX_NONE)
	{
		SetUpdateState(ETldmUpdateState::UpToDate, TEXT("No releases published yet."));
		return;
	}
	FString Tag;
	for (int32 i = Start + Marker.Len(); i < Page.Len(); ++i)
	{
		const TCHAR Ch = Page[i];
		if (Ch == TEXT('"') || Ch == TEXT('\'') || Ch == TEXT('?') || Ch == TEXT('#') || Ch == TEXT('<') || Ch == TEXT('&') || Ch == TEXT('/') || FChar::IsWhitespace(Ch))
		{
			break;
		}
		Tag.AppendChar(Ch);
	}
	if (Tag.IsEmpty())
	{
		SetUpdateState(ETldmUpdateState::Failed, TEXT("Could not read the release information."));
		return;
	}
	// No asset list here, so the download opens the release page, where the APK is one tap away.
	FinishCheck(Tag, FString::Printf(TEXT("https://github.com/%s/releases/tag/%s"), TLDM_UPDATE_REPO, *Tag));
}

void UTldmGameInstance::FinishCheck(FString Tag, const FString& Url)
{
	Tag.RemoveFromStart(TEXT("v"));
	Tag.RemoveFromStart(TEXT("V"));
	LatestVersion = Tag;
	DownloadUrl = Url;

	if (IsVersionNewer(LatestVersion, GetAppVersion()))
	{
		SetUpdateState(ETldmUpdateState::Available, FString::Printf(TEXT("Version %s is available."), *LatestVersion));
	}
	else
	{
		SetUpdateState(ETldmUpdateState::UpToDate, TEXT("You have the latest version."));
	}
}

bool UTldmGameInstance::IsVersionNewer(const FString& Candidate, const FString& Current)
{
	// Compare "1.10.2" style versions number by number, so 1.10 is newer than 1.9.
	TArray<FString> A;
	TArray<FString> B;
	Candidate.ParseIntoArray(A, TEXT("."));
	Current.ParseIntoArray(B, TEXT("."));
	const int32 Count = FMath::Max(A.Num(), B.Num());
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 X = A.IsValidIndex(i) ? FCString::Atoi(*A[i]) : 0;
		const int32 Y = B.IsValidIndex(i) ? FCString::Atoi(*B[i]) : 0;
		if (X != Y)
		{
			return X > Y;
		}
	}
	return false;
}

void UTldmGameInstance::OpenUpdateDownload() const
{
	if (!DownloadUrl.IsEmpty())
	{
		// Android does not let a sideloaded app install itself silently. The browser downloads
		// the APK and the visitor taps Install, which is the standard flow outside the Play Store.
		FPlatformProcess::LaunchURL(*DownloadUrl, nullptr, nullptr);
	}
}
