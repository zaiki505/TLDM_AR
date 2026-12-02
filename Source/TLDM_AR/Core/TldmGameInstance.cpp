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

void UTldmGameInstance::LoadSettings()
{
	if (GConfig)
	{
		GConfig->GetBool(SettingsSection, TEXT("DarkMode"), bDarkMode, GGameUserSettingsIni);
		GConfig->GetBool(SettingsSection, TEXT("AutoUpdate"), bAutoUpdate, GGameUserSettingsIni);
	}
}

void UTldmGameInstance::SaveSettings() const
{
	if (GConfig)
	{
		GConfig->SetBool(SettingsSection, TEXT("DarkMode"), bDarkMode, GGameUserSettingsIni);
		GConfig->SetBool(SettingsSection, TEXT("AutoUpdate"), bAutoUpdate, GGameUserSettingsIni);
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
		SetUpdateState(ETldmUpdateState::UpToDate, TEXT("No releases published yet."));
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

	FString Tag = Release->GetStringField(TEXT("tag_name"));
	Tag.RemoveFromStart(TEXT("v"));
	Tag.RemoveFromStart(TEXT("V"));
	LatestVersion = Tag;

	// Prefer a direct APK link; fall back to the release page.
	DownloadUrl = Release->GetStringField(TEXT("html_url"));
	const TArray<TSharedPtr<FJsonValue>>* Assets = nullptr;
	if (Release->TryGetArrayField(TEXT("assets"), Assets) && Assets)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Assets)
		{
			const TSharedPtr<FJsonObject>* Asset = nullptr;
			if (Value.IsValid() && Value->TryGetObject(Asset) && Asset && (*Asset)->GetStringField(TEXT("name")).EndsWith(TEXT(".apk")))
			{
				DownloadUrl = (*Asset)->GetStringField(TEXT("browser_download_url"));
				break;
			}
		}
	}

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
