# Game levels (CR-01, version 1.3.0)

Change request CR-01 turns the AR viewer into a three-level game. Every exhibit follows the same path, and all of it is set up in `Content/Data/Exhibits.json`, so a fourth exhibit needs data and a model, not new code.

| Level | Tab | Visitor goal | Unlock | Reward |
|---|---|---|---|---|
| 1 | Explore | Learn the AR controls | Open | Unlocks Level 2 |
| 2 | Discover | Find hidden hotspots, answer one question each | Finish Level 1 | 100 points per correct answer |
| 3 | Command | Finish a timed mission | Open from the start | Up to 500 points per mission |

Points from Level 2 and Level 3 add up across all exhibits. More points unlock more skin options. There are no stars, ranks or badges.

## Level 1: Explore

A checklist on the HUD ticks off three steps: place the model, pinch to resize (12 % change or more) and rotate (30 degrees or more, by drag or twist). In the virtual scene the model is placed automatically, so that step is already ticked. When all three are done, Discover unlocks for that exhibit and the unlock cue plays. The visitor cannot fail this level. No pins are shown in Level 1.

## Level 2: Discover

The five hotspots on each vehicle start hidden. Tapping near a part reveals the nearest hidden hotspot within 16 % of the screen width. The part animation plays, the info card opens, and the visitor can answer one multiple-choice question.

- Correct: +100 points (the `points` value of the quiz).
- Wrong: the correct answer is shown and no points are given, so the fact is still learned.
- Only the best result per question counts, so replaying cannot farm points. A missed question can be retried for its points.

Part animations, set per hotspot with `animation`:

| Value | What moves | Exhibits |
|---|---|---|
| `Rotor` | Main and tail rotor, or both propellers | Wasp, Twin Pioneer |
| `Radar` | Radar antenna sweeps | Patrol vessel |
| `Sonar` | Sonar ring pulses out | Patrol vessel |
| `Gun` | Forward gun trains left and right | Patrol vessel |
| `Flaps` | Flaps lower, then rise again | Twin Pioneer |
| `Pulse` (default) | The pin glows and swells | Any |

Only one part animation runs at a time, to protect the 30 FPS target.

## Level 3: Command

Command is the v1.2.0 Operate mode with a mission card on top. **Start mission** re-centres the vehicle, shows the markers and starts the timer. The active marker turns cyan. Finished markers disappear. **Free drive** hides the card for normal driving.

Score = `points` + `timeBonus` x (time left / time limit). The best score per exhibit is kept.

| Exhibit | Mission | Steps | Time |
|---|---|---|---|
| RMN Patrol Vessel | Harbour Patrol | 4 buoys, then radar on near the target ship | 120 s |
| Westland Wasp HAS.1 | Deck Landing | Take off, hover 3 s over the marker, land on the deck | 90 s |
| Twin Pioneer CC Mk1 | Short Field Landing | 4 aerial markers, then land and stop in the strip | 150 s |

### Mission step types

Positions are centimetres in model space, measured from where the vehicle starts. X points ahead of the start, Y to the right. The vehicle steers home beyond about 110 cm, so keep markers inside 90 cm.

| `type` | Done when | Fields used |
|---|---|---|
| `Reach` | Within `radius` of `location`. With `minAltitude` above 0 it must be flying, and the marker is an aerial hoop at `location.z`. Without it, the marker is a buoy. | `location`, `radius`, `minAltitude` |
| `TakeOff` | Altitude above `minAltitude` (default 15) | `minAltitude` |
| `Hover` | Airborne within `radius` for `holdSeconds` | `location`, `radius`, `minAltitude`, `holdSeconds` |
| `Land` | On the ground, nearly stopped, within `radius` | `location`, `radius` |
| `Radar` | Radar on and within `radius` of the target ship | `location`, `radius` |

Any step can also use `holdSeconds`. Tune `timeLimit` after testing with visitors (risk register: at least 3 people outside the team).

## Skins

Skins are listed once in `Exhibits.json` under `skins` and shared by every exhibit. The first one should need 0 points.

```json
{ "id": "gold", "name": "Gold", "points": 1200, "primary": "#C9A24A", "secondary": "#2A2A2A",
  "materials": { "westland-wasp": "/Game/Models/MI_Wasp_Gold.MI_Wasp_Gold" } }
```

- Placeholder models: `primary` recolours the hull or body, `secondary` the superstructure, stores or cheatline.
- Blender models: if `materials` has an entry for the exhibit id, that material replaces every slot on the mesh. Otherwise any material with a vector parameter named `SkinColor` is tinted with `primary`. Materials without that parameter keep their look.
- Visitors choose a skin on the exhibit page, which also previews it on the turntable.

## Saved progress

Progress is saved on the phone (save slot `TldmProgress`) with `UTldmProgressSubsystem` in `Source/TLDM_AR/Core/TldmProgress.cpp`. The app stays offline. The AR Reset button never clears progress. **About > Settings > Reset progress** (two taps) clears it, for example between museum demo sessions.

## Code map

| File | Role |
|---|---|
| `Core/TldmTypes.h` | Level enum, quiz, mission and skin data |
| `Core/TldmProgress.*` | Level manager: unlocks, points, skins, save file |
| `Core/TldmMission.*` | Runs a timed mission and scores it |
| `Core/TldmPlayerController.cpp` | Level switching, Level 1 checklist, tap to reveal, quiz answers, mission events and sounds |
| `AR/TldmExhibitActor.cpp` | Hidden pins, part animations, mission markers, skin colours |
| `UI/TldmARScreen.cpp` | Level tabs, checklist, quiz card, mission card, points chip |
| `UI/TldmDetailScreen.cpp` | Progress and skin picker on the exhibit page |
| `Core/TldmGameInstance.cpp` | Sound cues and music (see [AUDIO.md](AUDIO.md)) |
