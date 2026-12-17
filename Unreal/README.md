# Break Point | Harbour Club

An offline singles tennis game for Windows x64, built with Unreal Engine 5.9.
A 120 Hz simulation drives the ball, feet and racket. The game has 12 original
athletes with different deliveries, handedness, backhands and playing styles.
The three venues are Harbour Club on hard court, Solana on clay and Westmere
on grass.

## Play a packaged build

1. Extract the whole folder. Keep the `Engine` and `BreakPoint` folders beside
   **BreakPoint.exe**, then open that executable. The packaged game runs
   without Unreal Editor.
2. Use the mouse to pick players, surface, level and format. Click **Play
   Match**. Press **F11** for fullscreen, **F1** for controls or **F2** for
   graphics, volume and guides.
3. Use **A** or **D** to set your serving position. Hold **H** to toss. Aim
   with **A** or **D** and release the shot in the green zone. An early
   release risks going long. A late one risks the net. **J** gives extra
   clearance on a kick serve.
4. Run with **W A S D**. Hold a shot to turn the shoulders and start planting
   your feet. Aim with **A** or **D**. Hold through contact and release to
   recover. A second tap of **W** or **S** can take you past the braking point.

Read the [control sheet](PLAY.txt) for spin, touch, local two-player controls,
camera options, replay and the shot map.

| Key | Rally | Serve |
| --- | --- | --- |
| H | Flatter drive | Flat |
| J | Topspin | Kick |
| I | Slice | Slice |
| K | Drop | |
| L | Lob | |
| J + L | | Kick with sidespin |

Run in behind a deep ball for a volley. A high ball within reach becomes an
overhead. Early preparation gives a fuller swing, while a late block can
float short and invite a drive on the rise. A well-placed lob can beat an
opponent committed to moving forward.

## Inspect a stroke

The [swing guide](TECHNIQUE.md) walks through two forehands, two backhands
and the four serves with frame-stepping instructions and test measurements.

Press **F3** or click a player's name. Click a portrait to see that player's
strengths and a way to counter them. **Tab** changes the side you're choosing.
Selecting the other player's portrait swaps the two. **Enter** applies both
choices and **Esc** discards the draft.

Press **F4** in setup or on a roster card to watch the selected player.
Choose a stroke with **W/S** or the two arrows beside the shot name.
Press **B** to compare a pair of shots by the same player. Start with the
flat forehand and topspin. **Tab** compares the two players in your lineup
on the same stroke. Press the active comparison key again for one player.
Both tracks meet the ball on the same tick, even with different tosses.
The yellow mark on the timeline is string contact. A white mark indicates
the incoming bounce. The lower panel gives ball speed and spin at launch.

Press **T** to follow the hand in teal and the centre of the strings in
orange over the previous 0.19 seconds. Look at the gap between the two
paths as the hand moves forward and the racket drops. The upper panel
shows racket speed and the difference between shoulder and hip angles.
In a comparison, path angle measures the string centre's travel relative
to horizontal. A positive angle means the strings are moving upwards.
For a backhand comparison, select Nico Vale and Malik Dossou. Both prepare
with the racket-side foot forward. Vale keeps his chest side-on and
extends one arm. Dossou rotates through the ball with both hands.

| Control | Stroke viewer |
| --- | --- |
| **B** | Compare two shots by one player |
| **Tab** | Compare the same stroke by both players |
| **N** | Pause at impact |
| **T** | Show or hide swing paths and measurements |
| **F5** | Hide all panels. Press Esc or move the mouse to get the controls back |
| **Space** or **P** | Pause or play |
| **Left / Right** | Step one 120 Hz frame. Hold Shift for six |
| **C** | Cycle three-quarter, side, rear and front views |
| **Drag / Wheel** | Orbit the camera or zoom |
| **V** | Cycle eighth, quarter, half and full speed |
| **Home** | Reset the current camera |
| **Esc** | Go back to the same player |

### Five matchups to try

| Player | Build the point | Counter |
| --- | --- | --- |
| Nico Vale | Drive a one-handed backhand or stay low with slice. Follow it in. | Put heavy spin above his backhand shoulder. |
| Luca Berni | Work the left-handed forehand high into the backhand corner. | Take time away before the bounce gets high. |
| Malik Dossou | Use an early turn to block a fast serve deep. | Make him cover the short ball, then change direction. |
| Aron Reid | Disguise a drop shot and sprint after it. | Hold the baseline and get a pass below net height. |
| Ivo Salas | Step in on a rising ball and drive off either side. | Change the height and take him back behind the baseline. |

## Modes

- **Exhibition** offers four CPU levels and a tiebreak, short set, full set
  or best-of-three match. The server gets two attempts and service lets.
- **Local 2P** puts both players on one PC. The far player uses the arrow
  keys and 1–5. Player one can also use a controller.
- **Harbour Cup** has an eight-player draw. Finish a match to advance.
  The local checkpoint follows the point score. Press **U** in setup to
  resume, or **T** from pause and results to inspect the draw.
- **Practice** gives ten balls per drill. Choose serve targets, return,
  deep corners, a six-shot rally, first volley, drop volley, overhead or
  on the rise. Move before the green interval and start the shoulder turn
  when the cue appears. Holding through the hit gives a preparation reading.
  The practice guide follows the F2 bounce guide setting.

**Tab** shows match statistics. **G** opens the shot map. Use the mouse
wheel to filter and point at a landing for detail. **R** opens up to 36
seconds of recorded play. Use **N** and **B** to inspect hits and bounces,
**V** to change speed and **C** to toggle the replay view. Freeze with **P**
and drag the timeline or step with the arrow keys. In the close view, drag
to orbit and scroll to zoom. Returning to the match restores the live state.

Press **T** in a replay to pause at the nearest hit. The paths button
does the same thing. Watch the racket speed and angle as you step through
the swing. The impact panel keeps the recorded shot speed, spin and
preparation time in view. Use **N** to review the next hitter. **B**
returns to the line call and **R** returns to the match.

Choose automatic highlights in **F2**. On a replay, **Space** skips ahead
and **R** hands control to you for a closer look. A line decision uses the
ball's footprint on the court.

## Build the Unreal project

Use the UE 5.9 Windows editor and its C++ headers, Visual Studio 2022 with
C++ game development, a Windows SDK and the Python editor plugin. Local
character authoring also uses the installed MetaHuman Creator Core Data,
Blender 4.5 and Python with NumPy. The engine scripts check common Epic
Games locations. For a custom installation, set `UE_ROOT` to the directory
that contains `Engine`. Run the commands below from this directory.

```powershell
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" BreakPointEditor Win64 Development "-Project=$PWD\BreakPoint.uproject" -WaitMutex -NoHotReloadFromIDE
.\Tools\PrepareCourt.ps1
.\Tools\PreparePlayers.ps1
.\Tools\RenderRoster.ps1
.\Tests\Editor.ps1 -SkipCompile
& ".\Play Unreal.cmd" -test
```

If needed, pass the full program paths with `-Python` and `-Blender` to
the two preparation scripts. Close the editor while generating content.
A full player bake prepares the roster, clothing, body meshes, hair and
grandstand. `-PairOnly` is for rapid character iteration and skips assets
required for a release. Inputs stay local to this PC.

The portrait pass renders all twelve players offscreen. Repeat it after
changing a face or outfit. The Windows packager runs the pass if the
roster image is missing.

After preparing the content, **Play Unreal.cmd** starts the editor game
using existing binaries. **Play.cmd** rebuilds the editor module before
launching. The empty Entry map is intentional. The game mode builds the
arena at runtime. First startup may spend time compiling shaders.

### Package and verify

```powershell
.\Tools\PackageWindows.ps1 -Configuration Shipping
$game = ".\Saved\WindowsRelease\Shipping\Windows"
.\Tools\VerifyWindows.ps1 -GameDirectory $game -Check Match -Bootstrap
.\Tools\VerifyWindows.ps1 -GameDirectory $game -Check Practice -Bootstrap
.\Tools\VerifyWindows.ps1 -GameDirectory $game -Check Tour -Bootstrap
```

Verification launches the executable offscreen in a separate user
directory. It checks the completion code, result text and fresh image
count. Other checks include `Roster`, `Studio`, `Viewer`, `Broadcast` and
`Venues`. Screens are
in `Saved/PackageTests`. The normal player profile and cup use files named
`SaveGames/Harbour.dat` and `SaveGames/Cup.dat` under the game's Saved
directory. The test runs have their own profiles.

### Simulation and rendering tests

- `Tests/Editor.ps1` builds and runs the editor-only `BreakPoint.Match`
  tests. The rules, physics, returns and playing style groups share their
  implementation with `Tests/Run.cmd`. The HTML and JSON automation report
  goes in `Saved/MatchTests/Report`.
- `Tests/Editor.ps1 -SkipCompile -ContactAudit` measures both arms, the
  racket, planted feet and sound events over 144 simulated matches.
  Results go in `Saved/MatchTests/Contact.txt`. The match tests write
  `Patterns.csv` and `Technique.csv` for rally and joint analysis.
- `Tests/Contact.cmd -trace -detail -poses` checks fixed-timestep match
  samples, racket contact, grip, racket clearance, foot speed, face rotation
  and audio events. The motion tests follow every athlete through all
  four serves from the drop to the landing.
- `Tests/Movement.cmd` measures locomotion. `Tests/Spacing.cmd` checks input
  spacing. `Tests/Scout.cmd -profiles 2` compares tactics in seeded tiebreaks.
  `Tests/Scout.cmd -drills` evaluates keyboard timing across athletes and levels.
- `Tools/CaptureWindows.ps1` and `Tools/assemble_film.py` capture and assemble
  footage from the packaged game. They use the match simulation and a
  separate recording directory. The default range of 0 to 15 includes
  match play and replays. Use `-First 16 -Last 23` for eight demonstrations
  from the interactive viewer. Clips 16 to 19 cover the two forehands
  and both backhands. Clips 20 to 23 cover the serve, slice, volley and
  overhead. Use `-First 24 -Last 27` for synchronized comparison shots.
  These pause at contact for a closer look. The audio uses the game's
  sound effects and the same recording clock as the video.

## Source map

| Area | Main files under Source/BreakPoint |
| --- | --- |
| Input, menus, fixed clock, replay | Session.h, Menu.h, Review.h, HarbourGameMode.cpp |
| Rules, tournament, practice and persistence | Scoreboard.h, Competition.h, Training.h, CupCheckpoint.h, PlayerRecords.h |
| Player selection and scouting | PlayerSelection.h, PlayerSelectionScreen.cpp, PlayingStyle.h |
| Human and CPU controllers | Tactics.h (`IPlayer`), Roster.h, NetPosition.h, ReceivingPosition.h |
| Shot selection, timing and launch | Tactics.h, ShotIdentity.h, BallStrike.h, ContactAngle.h, ServePath.h, ServeReturn.h |
| Ball, line calls and net | Flight.h, ImpactPrint.h, LineReview.h, CourtMotion.h |
| Movement and contact | Rally.h, DepthKey.h, Interception.h, StrikeZone.h |
| Animation | StrokePose.h, StrokeTiming.h, SwingArc.h, DeliveryPose.h, ServiceSwing.h, ServeAction.h, Locomotion.h |
| Stroke techniques | ForehandDrive.h, BackhandDrive.h, ArmPath.h, FootPlant.h, StrikeZone.h |
| Stroke viewer | StrokeStudio.h, StrokeViewer.cpp, ViewerDiagnostics.cpp |
| Swing measurements and replay | RacketTrack.h, ReplayStroke.h, StrokeReview.cpp |
| Character presentation | HarbourFace.cpp, HarbourExpression.cpp, FittedStrands.cpp, CourtBody.h, MatchKit.h |
| Venues and crowd | Stadium.cpp, VenueDesign.cpp, Grandstand.cpp, StandCast.cpp |
| Audio and broadcast | SoundBank.h, MatchMix.h, Opening.cpp, MatchLive.cpp, PointHighlight.h, ShotMap.cpp |

## Art and distribution

The source includes a shared motion bank, original venue geometry,
materials and equipment tools. See the [rig sources](../tools/rig-source.md),
[Blender workflow](../tools/blender/README.md) and [production notes](CREDITS.txt).
Use `Tools/PrepareCourt.ps1 -RebuildVenue` to export the pavilion and the
three stadiums. The older base rig and club can be regenerated by running
`Tools/venue.py` on `../Art/Court-One.blend`.

The court generator recreates the materials under `Content/Harbour`.
The editor builds the full cast from local presets, fitted meshes and
hair guides. `Saved/Players`, `Saved/StandCast`, `Saved/Salon` and
`Content/HarbourPlayers` are local generated data and stay out of Git.
The packager copies the compact runtime geometry and cooks Unreal materials.
Deleting the local bake requires rerunning the preparation scripts.

The characters and performances are fictional. Ratings are game balance
values. This edition supports offline singles on Windows. The earlier
Direct3D playtest in `Playtest` has a separate renderer and feature set.
