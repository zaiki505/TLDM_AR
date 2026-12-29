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
| Drag to turn left and right (Explore, Discover) | Left click and drag, or Q / E |
| Pinch to resize | Mouse wheel |
| Two-finger twist (turn) | Q / E |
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
- `Build/Android/res/drawable*/splashscreen_portrait.png`, one file for each screen density. Android enlarges a picture that is only in plain `drawable` (3x on most phones), so do not put a single full-size picture there. To change the look, edit `Tools/LaunchImage/make_launch_image.py` and run it again. It copies the layout of `UI/TldmSplashScreen`.
- `Build/Android/res/drawable/splashscreen_landscape.png`, not used while the app is portrait only.
- App icons in `Build/Android/res/drawable-*/icon.png`.
- `bShowLaunchImage=True` in `Config/DefaultEngine.ini`.

After the launch image, the app shows its animated startup screen (`UI/TldmSplashScreen`) and then opens Home. On Android 8 and later, some launchers draw an adaptive icon. If the Unreal icon still appears there, set the foreground and background images in **Project Settings > Platforms > Android > Icons**.

### Interface pictures and fonts

The interface reads PNG files from `Content/UI/Icons` and fonts from `Content/UI/Fonts` while it runs. They are not Unreal assets.

- `Tools/Interface/make_pictures.py` draws the small parts and the sky behind the turntable (`ui`, `hero`, `tools.png`).
- `Tools/Interface/make_fonts.py` cuts the font files.
- `vehicles` holds one Blender render of each vehicle in each skin, in three views. Render them again when a model or a skin changes. `guide` holds the three pictures of How to play.
- `Tools/LiquidGlass/make_glass_material.py` builds the glass, scroll edge, turntable sky and table shadow materials. Run it in the editor after a change there.

## 5. Virtual scenes and vehicle models

### Scenes for when the camera is off

The harbour, the frigate and the airstrip are generated by the scripts in `Tools/Scenes` and imported to `Content/Scenes`:

| File | Role |
|---|---|
| `harbour.py`, `flight_deck.py`, `airstrip.py` | The shapes and the painted ground, in metres at real size, with the vehicle's nose along +X |
| `scene_lib.py` | Shared shapes, plants, islands and the list of paints |
| `build_scenes.py` | Bakes the light into the pictures and writes the FBX, PNG and size files to `source` |
| `import_scenes.py` | Imports `source` into Unreal and builds the materials |
| `preview_scene.py` | Renders a scene with its vehicle as the app frames it, without Unreal |

To change a scene: edit its script, run `python3 build_scenes.py shared source` once and then `python3 build_scenes.py harbour source` (needs `pip install bpy`), and run `import_scenes.py` with the command at the top of that file. Keep tall things low near the vehicle: anything higher than about a quarter of its distance from the vehicle can hide it when the scene turns. If a scene is missing, the app builds a simple one from basic shapes and prints `TLDM: could not load scene part` in the log.

### Vehicles

The three vehicles are Blender models in `Content/Models`, generated by the scripts in `Tools/Models`:

| File | Role |
|---|---|
| `patrol_vessel.py`, `westland_wasp.py`, `twin_pioneer.py` | The shapes, in metres at real size |
| `team_wasp.py`, `team_twin_pioneer.py`, `team_models.py` | Prepare the team's own Blender files of the Wasp and the Twin Pioneer. These are the versions in the app |
| `vehicle_lib.py` | Shared modelling helpers and the list of paints |
| `build_vehicles.py` | Bakes the textures and writes the FBX, PNG and pivot files to `source` |
| `import_vehicles.py` | Imports `source` into Unreal and builds `M_TldmVehicle` with one instance per vehicle |
| `preview_skins.py` | Renders a vehicle with a skin, without Unreal |

To change a vehicle: edit its script, run `python3 build_vehicles.py westland_wasp source` (needs `pip install bpy`), then run `import_vehicles.py` with the command at the top of that file.

The Wasp and the Twin Pioneer in the app come from the team's own Blender files, which are not in this repository. To prepare them again, name the files first:

```
TEAM_WASP=waspheliv4.blend python3 build_vehicles.py team_wasp source
TEAM_TWIN=twin_pioneer_v3.blend python3 build_vehicles.py team_twin_pioneer source
```

This turns the nose to +X, takes off the old markings, drops hidden faces, lowers the triangle count and bakes one texture set. Then run `import_vehicles.py`. For a plane, `groundPitch` in `Exhibits.json` is the angle at which it rests on its tail wheel, and `groundWheelX` is where its main wheels touch the ground.

To use a model made by hand:

1. Model at real size with the nose or bow along +X and Z up. 1 Unreal unit = 1 cm. Keep each part that moves as a separate object with its origin where it turns.
2. Import into `Content/Models/` as `SM_Name`, `SM_Name_Rotor` and so on. This folder is always cooked.
3. Edit the exhibit in `Content/Data/Exhibits.json`:
   ```json
   "meshPath": "/Game/Models/SM_Wasp.SM_Wasp",
   "meshScale": 0.07,
   "meshOffset": { "x": 4, "y": 0, "z": 0 },
   "movingParts": [
     { "role": "Rotor", "meshPath": "/Game/Models/SM_Wasp_Rotor.SM_Wasp_Rotor", "pivot": { "x": 0, "y": 0, "z": 270 } }
   ]
   ```
   `meshScale` brings the real size down to table size: a 10 m model at `0.07` is 70 cm long. `role` is `Rotor`, `TailRotor`, `Propeller`, `Flaps`, `Radar` or `Gun`. `pivot` is in the model's own centimetres, before `meshScale`.
4. Move each hotspot `offset` onto the right part. These are table-size centimetres, after `meshScale` and `meshOffset`.
5. Press Play. A wrong path prints `TLDM: could not load mesh` in the Output Log and the basic shapes appear instead.

For skins, use an instance of `M_TldmVehicle` or give your material the parameters `SkinPrimary`, `SkinSecondary`, `SkinCamouflage` and `SkinMetallic`. See [GAME_DESIGN.md](GAME_DESIGN.md#skins).

## 6. Editing content

- Game content (questions, part animations, missions, skins): `Content/Data/Exhibits.json`. The format is in [GAME_DESIGN.md](GAME_DESIGN.md).
- Sound files: `Content/Audio`. Names and import steps are in [AUDIO.md](AUDIO.md).
- Exhibit text and hotspots: `Content/Data/Exhibits.json`. The JSON file always wins when it can be read. Regenerate `Source/TLDM_AR/Core/TldmDefaultExhibits.h` when you want the fallback copy to match.
- `modelKind` is `Ship`, `Helicopter` or `Plane`. It decides the placeholder, the virtual scene and the Operate controls.
- Light brightness and FPS cap: `Config/DefaultGame.ini`, section `[/Script/TLDM_AR.TldmGameMode]`. No recompile needed.
- Colours for both themes: `Source/TLDM_AR/AR/TldmColors.h`. Each role has a light and a dark value.
- App version: `Source/TLDM_AR/Core/TldmVersion.h` and `VersionDisplayName` in `Config/DefaultEngine.ini`. Keep them equal. See [RELEASES.md](RELEASES.md).
- Check the exhibit text in the JSON against the museum labels before submission.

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
