# TLDM AR: Royal Malaysian Navy Museum

An augmented reality museum guide for Android, built in Unreal Engine 5.8. Visitors place 3D models of historical vessels and aircraft on a real table or floor, walk around them, read about each part, and operate them with simple controls.

This is the prototype for the BITM3113 Interactive Media Project Management proposal by **JEVENGERS** (Section 1, Group 6), Universiti Teknikal Malaysia Melaka (UTeM).

> Screenshots: add phone captures to `docs/images/` and link them here.

---

## Features

- **Camera AR.** ARCore finds flat surfaces. Tap to place a model, and it stays anchored while you walk around it.
- **Virtual scenes.** With the camera off, each vehicle appears in its own setting: a naval harbour for the ship, a frigate at sea for the helicopter, and a jungle airstrip for the aircraft. The scenes are 3D models with baked light, so they stay cheap to draw. Turning the model turns the whole scene with it, pinching resizes the two together, and a two-finger lift raises the whole scene, so the vehicle always stays on its sea, deck or runway. The vehicle stands around the middle of the screen, and moves up when a panel opens below it. The full lift brings its base almost to the middle, and less when the vehicle is enlarged, so its top stays below the panels.
- **Three game levels (v1.3.0), all open from the start.** Explore lets the visitor move the model freely and read the five gold pins on each vehicle. Discover hides the pins, names a part, and asks the visitor to tap it from memory and then answer its question. A wrong tap brings a tip instead of a penalty. Command adds a timed mission to the driving controls. See [docs/GAME_DESIGN.md](docs/GAME_DESIGN.md).
- **Points and skins.** Each vehicle has its own points. First-try finds, correct answers and missions on a vehicle unlock more colour schemes for that vehicle. Skins are chosen on the exhibit page or in AR. Progress is saved on the phone.
- **Controls.** Drag or twist two fingers to turn the model left and right, pinch to resize, and drag two fingers up or down to lift. With the camera on, a card offers a reset if the model drifts off its surface or out of view. In Command, a notched throttle, a circular helm, and controls that match each vehicle: radar and sonar on the ship; rotor, take-off and patrol on the helicopter; engines, flaps, take-off and circuit flying on the aircraft.
- **Sound.** Cues for right and wrong answers, checkpoints and unlocks, plus ambient music, all made for this app. See [docs/AUDIO.md](docs/AUDIO.md).
- **Three exhibits.** RMN Patrol Vessel, Westland Wasp HAS.1, and Twin Pioneer CC Mk1 (FM1064, *Lang Rajawali*).
- **Museum pages.** Home, where one tap starts any vehicle in AR, a searchable Collection, an exhibit page with a turntable, and an About page with four sub pages: Your progress, How to play, Settings, and Team and course.
- **Made for touch.** Every touch area is at least 48 dp, the main actions sit in reach of the thumb, and the AR controls stay small so the model is in view.
- **Light and dark themes,** and liquid glass throughout: a tab bar, buttons and AR controls that bend the picture behind them, elastic buttons that stretch with the finger, tab pages that slide side by side, and content that blurs away at the edge of a scroll.
- **Own startup screen** in place of the Unreal splash.
- **Update check.** The app compares its version with the latest GitHub release and offers the new APK.

## Tech stack

| Area | Choice |
|---|---|
| Engine | Unreal Engine 5.8, C++ |
| AR | Google ARCore plugin, Unreal Augmented Reality module |
| UI | UMG widgets built entirely in C++, no Widget Blueprints |
| Data | `Content/Data/Exhibits.json`, with a fallback copy compiled into the app |
| Updates | GitHub Releases API over HTTPS |
| Target | Android arm64, portrait, ARCore-certified phones |

All screens and the level setup are code and text. Binary Unreal assets cannot be merged in Git, so keeping the project in text lets five people work in parallel and review each other's changes in pull requests.

## Getting started

1. Install Unreal Engine 5.8 with Android support, and Visual Studio 2022 or 2026 with the **Game development with C++** workload.
2. Clone the repository with Git LFS installed:
   ```bash
   git lfs install
   git clone https://github.com/zaiki505/TLDM_AR.git
   ```
3. Open `TLDM_AR.uproject` and let Unreal build the module.
4. Press **Play** to test on PC. The camera is simulated with a grey floor.

The full guide, including the Android build and how to change the vehicle models, is in [docs/SETUP.md](docs/SETUP.md).

## Controls

| Action | Phone | PC (Play In Editor) |
|---|---|---|
| Place the model | Tap a detected surface | Left click |
| Rotate | Drag with one finger | Left click and drag |
| Resize | Pinch | Mouse wheel |
| Twist | Two-finger twist | Q / E |
| Lift | Two-finger drag up or down | R / F |
| Read about a part | Tap a gold pin | Left click a pin |

## Project structure

```
TLDM_AR.uproject
Build/Android/res/          Startup image and app icons for Android
Config/                     Engine, game and input settings
Content/Data/Exhibits.json  Exhibit text, categories and hotspot positions
Content/UI/Icons/           Interface icons (Material Icons, Apache 2.0) and pictures
Content/UI/Fonts/           Saira and Overpass (SIL Open Font License)
Source/TLDM_AR/
  Core/   Game mode, game instance (data, settings, updates), player controller, AR pawn
  AR/     AR session, reticle, exhibit models, virtual scenes, preview studio, colours
  UI/     Screen base and builders, splash, Home, Collection, Detail, About, AR page
docs/                       Setup, publishing and release guides
```

## Releases and auto update

The app checks `https://api.github.com/repos/zaiki505/TLDM_AR/releases/latest` when it starts, if automatic checks are on. When the release tag is newer than the installed version, Home shows a banner and About shows a Download button. Both open the APK attached to the release. Android then asks the visitor to confirm the install.

How to publish a release is in [docs/RELEASES.md](docs/RELEASES.md). How to push the code is in [docs/PUSH_TO_GITHUB.md](docs/PUSH_TO_GITHUB.md).

## Team

| Member | Role |
|---|---|
| Muhammad Uzair bin Shamsulbaharin | Project Manager, XR Developer |
| Muhammad Dhiya Mirza bin Mohd Farish | Editor, Co-Animator |
| Capuras Jeven John Gelaga | Animator, 3D Modeller |
| Daniel Dev bin Dev Anand | Technical Artist |
| Cheng Xin Hao | UI/UX Designer, 3D Generalist |

## Credits

- Interface icons: [Material Icons](https://fonts.google.com/icons) by Google, Apache License 2.0. See `Content/UI/Icons/LICENSE.txt`.
- Built with Unreal Engine. Unreal Engine is a trademark of Epic Games, Inc.
- Exhibit facts come from public museum and aviation history sources. Check them against the museum labels before submission.

This is a student project for coursework. It is not an official product of the Royal Malaysian Navy, the Royal Malaysian Air Force, or the museum.
