# Publishing a release (for the in-app update)

The app checks the latest GitHub release when it starts, if **Check automatically** is on in About. It can also be checked by hand with **Check now**.

How the check works:
1. The app asks `https://api.github.com/repos/zaiki505/TLDM-AR-app/releases/latest` for the newest published release.
2. It reads the release tag, for example `v1.2.0`, removes the leading `v`, and compares it with the version built into the app, number by number. `1.10.0` counts as newer than `1.9.0`.
3. If the release is newer, Home shows an update banner and About shows a **Download** button.
4. Download opens the first `.apk` file attached to the release. If there is none, it opens the release page.
5. Android downloads the APK and asks the visitor to allow installs from the browser, then to confirm the update.

Android only accepts the update when the new APK has the **same package name** (`com.jevengers.tldmar`), a **higher StoreVersion**, and the **same signing key** as the installed app.

---

## Steps for each release

### 1. Raise the version in two places

`Source/TLDM_AR/Core/TldmVersion.h`:

```cpp
#define TLDM_APP_VERSION TEXT("1.2.0")
```

`Config/DefaultEngine.ini`, section `[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]`:

```ini
VersionDisplayName=1.2.0
StoreVersion=3
```

`StoreVersion` is a whole number that must go up by at least 1 every release. Android uses it to decide that the APK is newer.

### 2. Package the APK

Build in Visual Studio, open the project, then **Platforms > Android > Package Project** (ASTC). Test it on a phone.

Rename the APK so visitors know what it is, for example `TLDM_AR-1.2.0.apk`.

### 3. Use the same signing key every time

A debug build is signed with the debug key of the PC that built it. An APK from another PC cannot update it, and Android shows "App not installed".

For the team, create one release key and keep it out of Git:
1. **Project Settings > Platforms > Android > Distribution Signing**.
2. Create a keystore with `keytool` (it comes with Android Studio), put it in `Build/Android/`, and fill in the alias and passwords.
3. Share the keystore file privately with the member who builds releases. `.gitignore` already excludes `*.keystore` and `*.jks`.

### 4. Commit and tag

```bash
git add .
git commit -m "Release 1.2.0"
git tag v1.2.0
git push
git push origin v1.2.0
```

### 5. Publish on GitHub

1. Open https://github.com/zaiki505/TLDM-AR-app/releases and click **Draft a new release**.
2. Choose the tag `v1.2.0`.
3. Title: `TLDM AR 1.2.0`. In the notes, list what changed.
4. Drag `TLDM_AR-1.2.0.apk` into the **Attach binaries** box and wait for the upload to finish.
5. Leave **Set as a pre-release** unticked. The API only returns the latest full release.
6. Click **Publish release**.

### 6. Check it works

Open the older version of the app on a phone, go to About, and tap **Check now**. It should say that version 1.2.0 is available, and **Download** should start the APK download.

## Notes

- GitHub allows 60 unauthenticated API requests per hour per network address. A classroom on one Wi-Fi network shares that limit, so some checks may fail during a demo. The app shows "GitHub answered with error 403." and keeps working.
- A draft release is invisible to the app. Only a published release counts.
- If a release is broken, delete it on GitHub or publish a fixed one with a higher version. The app always looks at the newest published release.
