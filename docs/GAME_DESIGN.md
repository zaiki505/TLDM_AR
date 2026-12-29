# Game levels (CR-01, version 1.3.0)

Change request CR-01 turns the AR viewer into a three-level game. Every exhibit follows the same path, and all of it is set up in `Content/Data/Exhibits.json`, so a fourth exhibit needs data and a model, not new code.

| Level | Tab | Visitor goal | Unlock | Reward |
|---|---|---|---|---|
| 1 | Explore | Learn and explore: move the model freely and read every hotspot | Open | No points; prepares the visitor for Level 2 |
| 2 | Discover | Find each named part from memory, then answer its question | Open | 50 points for a first-try find, 100 per correct answer |
| 3 | Command | Finish a timed mission | Open | Up to 500 points per mission |

No level ever locks. The visitor can switch between all three tabs at any time.

Each vehicle has its own points pool. Points from Level 2 and Level 3 on a vehicle count only for that vehicle, and only they unlock that vehicle's skins. The thresholds are the same for every vehicle (0, 300, 700 and 1200). The most one vehicle can earn is 5 x 150 + 500 = 1250 points, so Gold needs a fast mission run. There are no stars, ranks or badges. About > Your profile shows the sum over all vehicles, what the visitor has learned and what to try next.

## Level 1: Explore

Gold pins stand on stalks over the parts. Tapping a pin opens the interpretive card, plays the part animation and counts the hotspot as read. The arrows on the card step through every hotspot. The line at the top counts the parts read. When all five are read the cue plays and a panel suggests Discover. Nothing is locked or unlocked, and the visitor cannot fail this level. Read hotspots are saved, so a returning visitor keeps them.

### Moving the model (Explore and Discover)

- One-finger sideways drag turns the model left and right. The model always stays upright on its surface.
- With the camera off, the whole virtual scene turns with the model, so the vehicle keeps its place on the sea, deck or runway. The frigate's hangar and bridge fold down when they come round to the front, so they never hide the helicopter. In Command the scene can be turned in the same way, also during a mission: the whole course turns with the vehicle and its markers, and driving moves only the vehicle. Pinching resizes it there too while no mission runs: above normal size the vehicle may be larger than the screen, but the camera keeps its middle in view, and with the camera on it keeps its place in the room. During a mission the size stays as it is, because the mission sets its own view, and lifting stays off in all of Command.
- Two-finger twist also turns it left and right. Pinch resizes it (0.25x to 4x), and moving two fingers up or down lifts it (0 to 60 cm).
- Placing works as before: aim at a surface and tap. Reset also works as before.
- With the camera on, a card asks "Model drifted. Reset?" when the model's anchor stays more than 30 cm from every tracked floor or table for 2 seconds, when ARCore stops tracking the anchor, or when the anchor leaves the camera view. **Reset** clears the placement, as the Reset button does. **Keep** hides the card for 15 seconds. The card also hides by itself once the model is back in place. The app never resets on its own.

## Level 2: Discover

The pins are hidden, and a round starts when the visitor taps **Start**. Each round asks for every hotspot once, in a random order. A large prompt names one part and says what to do, for example "Find the Radar Mast. Tap it on the ship". It comes in just above the vehicle, then settles below the top line, where it also shows the tip after a miss. The visitor turns the model as needed and taps that part from memory. The nearest part within 16 % of the screen width counts as the tap.

- Found on the first tap: +50 points (`findPoints` in the quiz, default 50). The part animation plays and the card opens with the part's question.
- A wrong tap costs nothing. A ring marks it, and a line names the part that was tapped and gives a tip. The first tip gives the general area (towards the bow or nose, the middle, the stern or tail, or high up). The second tip gives the direction from the tapped part. After the third miss the gold pin of the right part appears. A find after a miss earns no find points but the question still counts in full.
- **Skip** moves to the next part. Closing the card also moves on.
- The card text stays hidden until the question is answered, since it would give the answer away.

After the find, the multiple-choice question for that part:

- Correct: +100 points (the `points` value of the quiz).
- Wrong: the correct answer is shown and no points are given, so the fact is still learned.
- Only the best result per find and per question counts, so replaying cannot farm points. A missed find or question can be retried in a later round for its points.
- When every part has been asked, the panel shows the round result (first-try finds, correct answers, new points) and a **Play again** button.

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

Command opens with a briefing: the goal, the time limit, the points and the best score so far. **Start mission** re-centres the vehicle, shows the markers and starts the timer. The active marker is gold. Finished markers disappear. **Drive freely** leaves the mission aside, and **Start mission** then stays at the top of the screen.

**Driving area.** When the vehicle reaches the edge, a red fence springs up ahead of it and runs along the edge, the side of the screen where the edge lies lights up red, and a tip says that it is turning back (at most every 10 seconds). Camera on: the vehicle may drive anywhere in view. When its middle reaches a screen edge, it turns back towards the start point, or towards the middle of the screen when the start point is out of view. It cannot go further out than 8% of the screen width past an edge, or 3 m from the start; the turn back starts at about 2.5 m. Camera off: the virtual camera follows the vehicle, so all of it stays on screen, and the vehicle turns back at the edge of a circle around the start point (123 cm, or 70 cm for the helicopter, which also stops before the hangar). The harbour keeps its own limits. Without a camera view (the exhibit page preview) the old 110 cm circle applies.

**Mission zoom.** When a mission starts, the view zooms out until the start point and every marker sit in the clear part of the screen, between the mission line and the throttle and helm. With the camera on, the model shrinks around its base, down to 0.25x at most. If even that is not enough, a message asks the visitor to aim the camera at the model. With the camera off, the virtual camera moves back along its line of sight instead, so the deck, runway and sea stay in proportion. When the mission ends or is stopped, or the visitor leaves Command, the size or camera position from before the mission comes back, and the vehicle drives itself back to its start point so it is in view, in 2 seconds at most. The view waits until it arrives, then zooms back in. Leaving Command after free driving does the same. Touching the throttle or helm on the way takes back control.

Score = `points` + `timeBonus` x (time left / time limit). The best score per exhibit is kept.

| Exhibit | Mission | Steps | Time |
|---|---|---|---|
| RMN Patrol Vessel | Harbour Patrol | 4 buoys, then radar on near the target ship | 120 s |
| Westland Wasp HAS.1 | Deck Landing | Take off, hover 3 s over the marker, land on the deck | 90 s |
| Twin Pioneer CC Mk1 | Short Field Landing | 4 aerial markers, then land and stop in the strip | 150 s |

### Mission step types

Positions are centimetres in model space, measured from where the vehicle starts. X points ahead of the start, Y to the right. The mission zoom fits any layout on screen, but markers within about 100 cm keep the vehicle a useful size.

| `type` | Done when | Fields used |
|---|---|---|
| `Reach` | Within `radius` of `location`. With `minAltitude` above 0 it must be flying, and the marker is an aerial hoop at `location.z`. Without it, the marker is a buoy. | `location`, `radius`, `minAltitude` |
| `TakeOff` | Altitude above `minAltitude` (default 15) | `minAltitude` |
| `Hover` | Airborne within `radius` for `holdSeconds` | `location`, `radius`, `minAltitude`, `holdSeconds` |
| `Land` | On the ground, nearly stopped, within `radius` | `location`, `radius` |
| `Radar` | Radar on and within `radius` of the target ship | `location`, `radius` |

Any step can also use `holdSeconds`. Tune `timeLimit` after testing with visitors (risk register: at least 3 people outside the team).

## Skins

Skins are listed once in `Exhibits.json` under `skins` and offered on every exhibit. Each exhibit unlocks them with its own points. The first one should need 0 points.

```json
{ "id": "gold", "name": "Gold", "points": 1200, "primary": "#C9A24A", "secondary": "#2A2A2A", "metallic": 0.6,
  "materials": {} }
```

- `primary` recolours the hull or body, `secondary` the superstructure, torpedo or cheatline. Markings, glass, tyres and engines keep their own colours.
- `camouflage` (0 to 1) mixes both colours in a camouflage pattern. `metallic` (0 to 1) makes the paint look like metal.
- `materials` can name a different material for one exhibit id. It then replaces the vehicle's own material for that skin.
- Visitors choose a skin on the exhibit page, which also previews it on the turntable, or open **Tools > Skin** in AR.

## Saved progress

Progress is saved on the phone (save slot `TldmProgress`) with `UTldmProgressSubsystem` in `Source/TLDM_AR/Core/TldmProgress.cpp`. The app stays offline. The AR Reset button never clears progress. **About > Settings > Clear all progress** (two taps) clears it, for example between museum demo sessions.

## Code map

| File | Role |
|---|---|
| `Core/TldmTypes.h` | Level enum, quiz, mission and skin data |
| `Core/TldmProgress.*` | Level manager: read hotspots, finds, answers, points, skins, save file |
| `Core/TldmMission.*` | Runs a timed mission and scores it |
| `Core/TldmPlayerController.cpp` | Level switching, turning, drift prompt, Level 2 rounds and tips, quiz answers, mission events and sounds |
| `AR/TldmExhibitActor.cpp` | Hidden pins, part animations, mission markers, skin colours |
| `UI/TldmARScreen.cpp` | Everything on the AR page: top line, part card and question, bottom panels, throttle and helm, level switch, tools |
| `UI/TldmPinLayer.cpp` | The gold pins, drawn on the screen so they keep a finger's width between them |
| `UI/TldmDetailScreen.cpp` | Exhibit page: turntable, the three levels, skins |
| `UI/TldmAboutScreen.cpp` | About main page and its sub pages: Your progress, How to play, Settings, Team and course |
| `Core/TldmGameInstance.cpp` | Sound cues and music (see [AUDIO.md](AUDIO.md)) |
