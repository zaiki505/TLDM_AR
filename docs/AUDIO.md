# Sounds

The app plays five short cues, one ambient music track and an engine loop for each kind of vehicle. If a sound is missing, the app stays silent for that cue and keeps working.

The sounds were made for this app by the script `Tools/Audio/make_sounds.py`. Nothing in them is recorded, sampled or downloaded, so there is no outside licence or credit to record.

To replace one with a team recording, save it over the file of the same name in `Tools/Audio/wav/`, then run `Tools/Audio/import_sounds.py` (the command is at the top of the script). The manual steps in section 2 also work.

## 1. Names the app looks for

Import every file into `Content/Audio/` and give the asset exactly this name:

| Asset name | When it plays | Suggested length |
|---|---|---|
| `SFX_Success` | Correct answer, mission checkpoint reached, mission complete | 0.5 to 1 s |
| `SFX_Failure` | Wrong part tapped, wrong answer, mission time is up | 0.5 to 1 s |
| `SFX_Unlock` | Level 1 complete, Discover round finished, new skin unlocked | 1 to 2 s |
| `SFX_Reveal` | A pin is read for the first time in Explore, or a hidden part is found in Discover | under 1 s |
| `SFX_Sonar` | The patrol vessel's Sonar ping | 1 to 2 s |
| `ENG_Ship` | Patrol vessel engines, in Command | loop, 5 to 10 s |
| `ENG_Helicopter` | Westland Wasp rotor, whenever it turns | loop, 5 to 10 s |
| `ENG_Plane` | Twin Pioneer engines, whenever they run | loop, 5 to 10 s |
| `MUS_Ambient` | Ambient music, from the Home page onwards, on a loop | 1 to 3 min |

The app loads `/Game/Audio/<Name>.<Name>`, so the folder and the name must match exactly, including capital letters.

## 2. Import steps (Unreal Editor)

1. Save the files as **WAV**, 16-bit, 44.1 kHz or 48 kHz. Mono is enough for the cues. Stereo is fine for the music.
2. In the Content Browser, open the `Audio` folder (create it under `Content` if it is missing).
3. Drag the WAV files in. Unreal creates one Sound Wave asset per file.
4. Rename each asset to the name in the table above (F2).
5. Open `MUS_Ambient` and the three `ENG_` sounds, and tick **Looping** in the Details panel, then save. The cues must **not** loop.
6. Optional: lower a cue that is too loud with **Volume** on the same panel. Record or export new files with peaks near full scale, because the app does not make a sound louder than its file.
7. Save all, then press Play. Answer a question or tap a hidden part to hear the cues.

The app changes the pitch and volume of an engine loop with the throttle (`TickEngineSound` in `Source/TLDM_AR/AR/TldmExhibitActor.cpp`), so record or pick a loop at a steady cruise. Engines are softer in Explore and Discover, where the visitor reads.

`Config/DefaultGame.ini` already cooks `/Game/Audio`, so the files go into the APK with no extra setting.

## 3. Using other names or more sounds

The names live in `UTldmGameInstance::PlaySound` and `UTldmGameInstance::StartMusic` in `Source/TLDM_AR/Core/TldmGameInstance.cpp`. To add a cue:

1. Add a value to `ETldmSound` in `Source/TLDM_AR/Core/TldmTypes.h`.
2. Map it to an asset name in the `switch` inside `PlaySound`.
3. Call `GI->PlaySound(ETldmSound::YourCue)` where it should play.

## 4. Checking it works

- The Output Log prints `Sound not added yet: /Game/Audio/...` once for each missing file. That line names the exact asset the app expected.
- **About > Settings > Sound** turns all audio on or off, and has a volume slider each for background music, vehicle sounds (engines, rotor and sonar) and sound effects. The choices are saved on the phone. The loudest setting of each slider is `VolumeMax` in `TldmGameInstance.cpp`.
- Keep files small. The cues, engine loops and compressed music track add only a few MB to the APK.

Audio files are binary, so they go through Git LFS like the other `.uasset` files (see `.gitattributes`).
