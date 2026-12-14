# Setup and development guide

Unreal Engine 5.8 C++ project. Target: Android phones with ARCore, portrait, 30 FPS cap.

---

## 1. How the project is built, and why

**Everything is C++ and text.** All screens are UMG widgets built in code (`UTldmScreen::BuildUI`). The level `L_Main` is empty, and the game mode spawns the lights. Binary `.uasset` and `.umap` files cannot be merged in Git, so five people editing one Widget Blueprint or one map would lose work. Text files merge cleanly in a pull request, which matches the ground rules in Section 8.2 of the proposal.

**Exhibit content is data, not code.** Names, descriptions, hotspot text and hotspot positions are in `Content/Data/Exhibits.json`. The Editor and Co-Animator can update museum text without touching C++. A copy is compiled into the app as a fallback, so the app never starts empty.

**The exhibit actor has three layers.**
- `AnchorRoot` is pinned to the real surface. ARCore corrects its transform every frame.
- `ModelPivot` holds the user's rotation and pinch scale, so ARCore never undoes a user edit.
- `SimRoot` holds simulation movement, altitude and wave motion. The model and pins sit under it and travel together.

**Desktop preview mode.** On PC the AR manager swaps ARCore for a virtual floor and a fixed camera. Every screen and gesture can be tested with Play In Editor. A phone is only needed for the real camera check.

**Settings are saved per device.** Dark mode and the automatic update check are stored in `GameUserSettings.ini`, section `[TLDM]`.

## 2. First-time setup (once per machine)

1. Install Unreal Engine 5.8 from the Epic Games Launcher. Under the engine's **Options**, tick **Android** under Target Platforms.
2. Install Visual Studio 2022 or 2026 with the **Game development with C++** workload and the .NET Framework 4.8.1 SDK.
3. Double-click `TLDM_AR.uproject`. When asked to rebuild missing modules, click **Yes**. The first compile takes a few minutes.
   - If it fails, right-click the `.uproject`, choose **Generate Visual Studio project files**, open `TLDM_AR.sln`, set **Development Editor / Win64**, build with Ctrl+Shift+B, and read the first error in the Output window.
4. If `Content/Maps/L_Main.umap` is missing: **File > New Level > Empty Level**, then **Save Current Level As** `Content/Maps/L_Main`.
5. Check **Edit > Plugins**: **Google ARCore** is enabled.

## 3. Testing in the editor

Set a phone-shaped window first: **Editor Preferences > Level Editor > Play > New Window Size**, for example 540 x 1170. Then **Play > New Editor Window (PIE)**.

| Phone gesture | Editor equivalent |
|---|---|
| Tap | Left click |
| Drag to turn any way (Explore, Discover) | Left click and drag, or Q / E (left and right) and Z / X (tip) |
| Pinch to resize | Mouse wheel |
| Two-finger twist (roll) | C / V |
| Two-finger lift | R / F |
| Android back button | Esc (Esc also stops PIE) |

With the camera off you get the virtual scene for the selected vehicle. With the camera on, the editor fakes AR: the status shows "(preview)" and you place the model on a grey floor.

The update check also runs in the editor. Until a release exists on GitHub, About shows "No releases published yet."

## 4. Building for Android

1. Install Android Studio and the SDK and NDK versions that the Unreal 5.8 Android documentation lists. Run `SetupAndroid.bat` from the engine's `Extras/Android` folder, then restart the PC.
2. **Project Settings > Platforms > Android**: click **Configure Now** and **Accept SDK License**. The package name is `com.jevengers.tldmar`.
3. Enable developer mode and USB debugging on the phone. The phone must be ARCore certified and have **Google Play Services for AR** installed.
4. Use **Platforms > Android > Package Project**, choose the ASTC format, and pick an output folder.
5. Run `Install_TLDM_AR-arm64.bat` from the output folder with the phone plugged in.

Use Package Project rather than Launch. Launch streams files through the Android File Server, which caused an "app not responding" error on the test phone.

### Startup screen and icon

The Unreal splash is replaced by the app's own launch image:
- `Build/Android/res/drawable/splashscreen_portrait.png` (1080 x 1920) and `splashscreen_landscape.png`.
- App icons in `Build/Android/res/drawable-*/icon.png`.
- `bShowLaunchImage=True` in `Config/DefaultEngine.ini`.

After the launch image, the app shows its animated startup screen (`UI/TldmSplashScreen`) and then opens Home. On Android 8 and later, some launchers draw an adaptive icon. If the Unreal icon still appears there, set the foreground and background images in **Project Settings > Platforms > Android > Icons**.

## 5. Replacing placeholders with Blender models

1. Export from Blender as FBX with 1 unit = 1 cm, nose or bow along +X, Z up. Keep a rotor as a separate object if it should spin.
2. Import into `Content/Models/` with the naming from the proposal: `SM_Wasp`, `SM_Wasp_Rotor`, `M_...`, `T_...`. This folder is always cooked.
3. Right-click the mesh, **Copy Reference**, and keep only the part inside the quotes, for example `/Game/Models/SM_Wasp.SM_Wasp`.
4. Edit the exhibit in `Content/Data/Exhibits.json`:
   ```json
   "meshPath": "/Game/Models/SM_Wasp.SM_Wasp",
   "meshScale": 0.25,
   "rotorMeshPath": "/Game/Models/SM_Wasp_Rotor.SM_Wasp_Rotor",
   "rotorOffset": { "x": 2, "y": 0, "z": 32 }
   ```
   `meshScale` brings a full-size model down to table size. A 10 m model becomes about 50 cm with `0.05`.
5. Move each hotspot `offset` onto the right part of the model. Values are centimetres in model space, before `meshScale`.
6. Press Play. A wrong path prints `TLDM: could not load mesh` in the Output Log and the placeholder appears instead.

Skins on a Blender model: add a `SkinColor` vector parameter to its material, or make one material per skin and list it under `materials` in the skin. See [GAME_DESIGN.md](GAME_DESIGN.md#skins).

A custom mesh is one piece, so moving parts on the placeholders (ship radar, aircraft propellers and flaps) do not animate on it. Export those parts as separate meshes if they need to move, and add a path field for each, in the same way as the rotor.

## 6. Editing content

- Game content (questions, part animations, missions, skins): `Content/Data/Exhibits.json`. The format is in [GAME_DESIGN.md](GAME_DESIGN.md).
- Sound files: `Content/Audio`. Names and import steps are in [AUDIO.md](AUDIO.md).
- Exhibit text and hotspots: `Content/Data/Exhibits.json`. The JSON file always wins when it can be read. Regenerate `Source/TLDM_AR/Core/TldmDefaultExhibits.h` when you want the fallback copy to match.
- `modelKind` is `Ship`, `Helicopter` or `Plane`. It decides the placeholder, the virtual scene and the Operate controls.
- Light brightness and FPS cap: `Config/DefaultGame.ini`, section `[/Script/TLDM_AR.TldmGameMode]`. No recompile needed.
- Colours for both themes: `Source/TLDM_AR/AR/TldmColors.h`. Each role has a light and a dark value.
- App version: `Source/TLDM_AR/Core/TldmVersion.h` and `VersionDisplayName` in `Config/DefaultEngine.ini`. Keep them equal. See [RELEASES.md](RELEASES.md).
- Text marked **TEAM NOTE** in the JSON must be checked against the museum labels before submission.

## 7. Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| "Could not be compiled" when opening the project | Build from Visual Studio to see the real error (section 2, step 3). |
| Black screen instead of the camera | ARCore with the Vulkan renderer. Try toggling **Support Vulkan** and **Support OpenGL ES3.2** in the Android settings. |
| Status stays on "Scanning surface" | Room too dark or surface too plain. Use a patterned table or floor in good light. |
| "AR unavailable" | Phone not ARCore certified, Play Services for AR missing, or camera permission denied. |
| Icons missing on the phone | `UI/Icons` is not staged. Check **Additional Non-Asset Directories to Package** contains `UI/Icons`. |
| Update check shows an error | "Could not reach GitHub" means no internet. "Error 403" means the GitHub API limit of 60 checks per hour per network was reached. Try again later. |
| Virtual joysticks on screen | Set **Project Settings > Input > Default Touch Interface** to None. |
| No exhibits in the packaged app | `Data` is not staged. Check **Additional Non-Asset Directories to Package** contains `Data`. The fallback should still load. |

## 8. Folder map

```
TLDM_AR.uproject
Build/Android/res/          Launch image and icons
Config/                     Engine, game, input settings
Content/Data/Exhibits.json  All museum text and hotspot positions
Content/UI/Icons/           Interface icons
Source/TLDM_AR/
  Core/   Game mode, game instance (data, settings, updates), player controller, AR pawn, version
  AR/     AR session, reticle, exhibit actor, virtual stage, preview studio, colours
  UI/     Screen base and builders, gesture layer, Splash, Home, Collection, Detail, About, AR page
```
