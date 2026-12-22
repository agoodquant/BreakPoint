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
   clearance on a kick serve. For a pre-serve bounce, tap **B** or click
   **Bounce**. Hold a serve key through the catch to flow into the toss.
4. Run with **W A S D**. Hold a shot to turn the shoulders and start planting
   your feet. Aim with **A** or **D**. Hold through contact and release to
   recover. A second tap of **W** or **S** can take you past the braking point.

Read the [control sheet](PLAY.txt) for spin, touch, local two-player controls,
camera options, replay and the shot map.

**Q** switches between the main camera and a moving view behind the
baseline. **C** cycles through main, low, high and tracking views during
play. **F5** clears or restores the overlays. Pause still shows the menu.

With **Auto Replays** enabled, the main match camera stays with the
ball through the call, then cuts to a reaction during the walk back.
Nothing is added to the wait for the next serve. Low, high and tracking
views skip that reaction. Turn off **Auto Replays** to stay with the
chosen court view throughout.

The reaction follows the call and the player. Routine points bring a
small nod. A winner under pressure can bring a low pull, a turn towards
the box or a raised fist. On an error the player can look down, bring
up the racket and check the strings. The fit uses the fingertips of
the selected player and the near edge of the hoop.

**F2** changes graphics and frame limits. For a 30 Hz display, click
**30 FPS Preset** in Settings or press **F8** there. This selects
**Performance**, **FXAA** and the 30 fps limit. Press **F8** in Settings
again to undo, until you edit a display setting or restart the game.
On faster displays try a 45 or 60 fps limit.

Performance targets 720p on screens up to 4K. With FXAA, sustained slow
frames can lower the moving 3D picture to 630p and then 540p on a 16:9
screen. It steps back up when the PC has time to spare. Pausing brings
back full preset detail. The score and menus stay at display resolution.
Balanced, Native and Temporal AA keep a fixed resolution.

Performance uses lighter front-row models throughout play, including
replays. Balanced uses them on the tracking camera. Faces keep their
close-up detail. New profiles start with a 60 fps cap. Menus cap at
45 fps and an unfocused window at 15 fps. The ball and stroke simulation
stays at 120 Hz.

The two baselines have different sounds. At the far end the direct
strike is softer and the shoe noise falls away. The arrival of each wall
reflection depends on where the shot was hit. **F2** gives separate
volume controls for court sounds and the crowd.

Listen for the pace and the quality of contact. A flat drive cracks,
topspin brushes up the ball, a slice has a brighter rasp and a lob has
a lighter ring. Even a slow lob keeps its own character. A late turn or
a jammed return leaves a shorter, hollow sound. In a replay you hear
the original strike at the playback speed. [How the sound works](SOUND.md)

| Key | Rally | Serve |
| --- | --- | --- |
| H | Flatter drive | Flat |
| J | Topspin | Kick |
| I | Slice | Slice |
| K | Drop | |
| L | Lob | |
| J + I | | Kick with sidespin |

Run in behind a deep ball for a volley. A high ball within reach becomes an
overhead. Early preparation gives a fuller swing, while a late block can
float short and invite a drive on the rise. A well-placed lob can beat an
opponent committed to moving forward.

## Between points

For a match that stays on court, open **F2**, set **Match Pace** to
**Continuous**, and turn **Auto Replays** off. Start with **Enter**.
Both players finish the rally, turn back and settle into position before
the next toss. **Space** or **Next serve** jumps straight to the line.
If a replay is playing, **Space** skips the replay first.

The default **Quick** setting starts the next point after about two
seconds. Choose either pace in Exhibition, Harbour Cup or local play.
Changes apply at the next point, fault or let call. Practice keeps its
short gaps. Match TV always shows the walk.

On a fault or let, the server returns to the spot they served from,
even after a run forward. A let repeats the same attempt. Use **A**
and **D** to move again before tossing. To skip the walk without serving
by mistake, release your shot key and press it again when you are ready.

## Solana Final

Click **Solana Final** or press **F9** at setup. Watch Nico Vale and
Pau Rios play one set on clay at the highest CPU level. The exhibition
opens on a repeatable draw. Both players decide each shot as the ball
travels. Press **F7** to play a point on the near side, then watch how
the match unfolds from your return. Leave with **Esc** twice during play
to restore your previous lineup, court, format, lighting and camera.

In the introductions, Vale checks the ball before looking across the
net. Rios rolls the grip and settles onto his forefeet. Press **Enter**
to skip straight to the first serve.

On selected long points, the first replay follows the hitter who set up
the finish. The next angle shows the winner. To see a different stroke,
press **R** for replay, then **Q** or click **Close-up**. Press **N** to
advance to the next hit. **H** follows the grip. Press it again to return
to the same angle on the player. **Q** pulls back to courtside. During
live play **Q** selects the tracking camera and **H** hits flat.

Watch the wide shots. The outside shoe skids into the stop, bears
weight as the hips reverse, then rolls free for the first recovery
step. Vale can drive a high backhand and slice under a skid. Rios
uses higher topspin when stretched. Both can follow a deep shot
into open space and finish at net.

The main camera at Solana looks down from the upper tier. It holds
steady through the middle of an exchange and eases across on wide runs.
Look for the shoe tracking through the dust as the outside knee bends,
especially when Rios changes direction. In the daytime the roof shadow
moves as the set unfolds. Pause or revisit a stroke and its original
light follows it. **X** changes the lighting. **C** cycles cameras.
In Match TV the main view has a compact score at the lower left.
**F5** clears the picture.

## Match TV

Select **Exhibition** in setup. Pick both players, venue, difficulty and
match length. Click **Match TV**, press **F7** or squeeze the left trigger.
Both players use the live match simulation. You can leave it running for
a complete match, check the stats with **Tab** or join for one point.

Press **F7** before the first toss to play the near side immediately.
During a rally or automatic replay **F7** reserves the next point.
Press it again to cancel.
Your turn includes lets and second serves. The game returns to watch mode
as soon as the point ends. Rematches stay in Match TV. The results leave
your saved record and cup untouched. Press **Esc** twice to leave a live
match or once at the result screen.

Players walk to their next positions, turning from the net and setting
one foot at a time. Press **Space** or click **Next serve** to skip the
walk. A point reserved with **F7** stays reserved. During a slow replay
**Space** skips just the replay.

Try **F5** to clear the screen and **Q** to follow the near player.
To keep the same camera on the walk, turn off **Auto Replays** in **F2**.
Capture number **44** in `Tools/CaptureWindows.ps1` follows a live
first rally, the request to play and the return to TV after the next point.

## Watch points

Click **Watch Points** or press **F6** in setup. The game plays seven rallies
with the usual ball physics and controllers. Switch with **W/S**. Press
**C** for a different court view or to follow either player. In a follow
view, drag to orbit, scroll to zoom and press **Home** to reset. Try **Q**
then **F5** to watch a rally from the near baseline without overlays.
For a full 24-shot exchange on clay, tap **W** once from the first point.
The next rally loads in small batches as the current one plays.

Press **Z** or click **Slow Replay** to move courtside with the last
hitter. Before the first hit you see the serve. When paused, you get the
nearest contact. The replay eases down to 17% speed as the ball reaches
the strings, then speeds up through the finish. Press **N** during the
close-up to follow the next hitter. Pause, step or orbit to study the shot.
Let the replay finish, or press **Z** or **Esc**, to return to your
original angle, time, play speed and pause state.

Press **N** for the next contact, **Space** to resume and **V** to change
speed. Drag the timeline or use **Left / Right** to step through a split
step or a change of direction. Hold **Shift** to move six ticks at a time.
**F5** hides the display. **Esc** or **F6** restores your original setup.

### Play the finish

Press **Enter** during any point. The game rewinds or advances
to a key shot, freezes on the opponent's strings and gives you the near
player. Move or swing to start. Complete the point against the CPU.
**R** restores the original ball and both players' momentum. **P** pauses
or resumes. **N** in pause or results advances to another challenge.
**Esc** returns to the same moment in the original recording. Wins count
once per challenge until you close Watch Points. They do not affect cup
or career records.

The [movement guide](MOVEMENT.md) pairs moments from the matches and
coaching sessions with things you can try in the game.

After a return, press **B** on the result to see your first shot beside
the original. Both freeze at contact. Step back to compare footwork or
press **T** for hand and string paths. **R** goes straight back to the
same incoming ball. **Esc** closes the comparison.

## Inspect a stroke

The [swing guide](TECHNIQUE.md) walks through two forehands, two backhands
and the four serves with frame-stepping instructions and test measurements.

Press **F3** or click a player's name. Click a portrait to see that player's
strengths and a way to counter them. **Tab** changes the side you're choosing.
Selecting the other player's portrait swaps the two. **Enter** applies both
choices and **Esc** discards the draft.

Press **F4** in setup or on a roster card to watch the selected player.
Choose a stroke with **W/S** or the two arrows beside the shot name.
For a single player, press **Q** or click **Close-up**. Vale and Rios
have individually fitted facial movements, with separate timing for the
jaw, lips and cheeks. Look for the chest lifting during preparation, the
grip closing at impact and the shoulders settling on the follow-through.
On Vale’s serve, start with his left hand. Watch the thumb and fingertips
release the ball, then follow his eyes under the cap as he tracks the toss.
As he extends, look at the muscles between the jaw and the collar. Watch
how they relax as he lowers his chin. On Rios’s backhand, watch the upper
hand tighten around the grip and the shadow of his arm cross his shirt.
On a forehand, step past contact to see his eyes lead his head out of the turn.
His free hand opens across his chest, index finger first. Compare that
with the way he keeps both hands on the racket through a backhand.
Use **F5** to clear the panels and **N** to hold contact.
Press **F** or click **Racket** to fit the head, arm, racket and ball
in one shot. Press **F** again for the face. Both views use the same
frame, so you can compare the eyes and the strings at contact. This also
works in a **Q** close-up during a manual replay. Scroll or use **+** and
**−** for finer control. **Home** restores the original angle and zoom.

**H** or the **Hands** button follows the grip. Drag to orbit and use the
wheel to zoom. Press **H** again to return to your previous view. Each
angle remembers its own zoom and orbit. The stroke viewer shows the
speeds of the handle and the centre of the strings in km/h. Both come
from the recorded swing and stay the same at any playback speed.
Try Rios’s backhand drive. Press **N** for contact, step back with
**Shift + Left**, then move forward a frame at a time. Watch his upper
hand settle and the racket head accelerate past the handle.

In a paused **Q** close-up, use **W/S** or the stroke arrows to compare
the same moment on the next shot. Step back six ticks, for example,
to see both players 50 ms before impact. During playback each new
stroke starts at its windup. You can also use this in a point replay
by opening the stroke with **G** and choosing **Q**.

Press **B** to compare a pair of shots by the same player. Start with the
flat forehand and topspin. **Tab** compares the two players in your lineup
on the same stroke. Press the active comparison key again for one player.
Both tracks meet the ball on the same tick, even with different tosses.
The yellow mark on the timeline is string contact. A white mark indicates
the incoming bounce. The lower panel gives ball speed and spin at launch.

Press **T** to follow the hand in teal and the centre of the strings in
orange over the previous 0.19 seconds. Look at the gap between the two
paths as the hand moves forward and the racket drops. The upper panel
shows racket speed and an overhead view of the turn. The green shoulder
line and blue hip line both show a square on the racket side. The net is
at the top. Faded lines show the preceding 75 ms. Try **N**, step back
with **Shift + Left** and watch the hips start to open while the shoulders
are still turned. The gap gets smaller as the shoulders catch up.
In a comparison, path angle measures the string centre's travel relative
to horizontal. A positive angle means the strings are moving upwards.
For a backhand comparison, select Nico Vale and Malik Dossou. Both prepare
with the racket-side foot forward. Vale keeps his chest side-on and
extends one arm. Dossou rotates through the ball with both hands.

| Control | Stroke viewer |
| --- | --- |
| **Q** | Frame the player or pull back to the full stroke |
| **F** | Switch between face and full racket in a close-up |
| **H** | See the grip in a close-up or return to the previous angle |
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

If you have all twelve `Saved/Players/*.limbs` files from an earlier build,
run `python Tools/fit_limbs.py` with NumPy installed to update the hands.
A full `PreparePlayers.ps1` run already includes this step. The BPS3 skin
format adds four weights per guide hand vertex for independent finger
movement. Older BPS2 files still load with the original shared curl.

The player workshop samples facial controls from the installed MetaHuman
DNA using the editor's RigLogic module. Blender fits the resulting
actions to each finalist. Keep the source DNA, intermediate action files,
meshes, textures and portraits local. The Windows package includes the
fitted runtime data for Vale and Rios in the cooked game.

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
.\Tools\VerifyWindows.ps1 -GameDirectory $game -Check Solana -Bootstrap
.\Tools\VerifyWindows.ps1 -GameDirectory $game -Check Finalists -Bootstrap
```

If disk space is tight, add `-StageOnly` and use
`Saved\StagedBuilds\Windows` as the game directory. This produces one
playable copy. A later packaging run can replace that staging folder.

Verification launches the executable offscreen in a separate user
directory. It checks the completion code, result text and fresh image
count. Other checks include `Roster`, `Studio`, `Viewer`, `Broadcast` and
`Venues`. Screens are
in `Saved/PackageTests`. The normal player profile and cup use files named
`SaveGames/Harbour.dat` and `SaveGames/Cup.dat` under the game's Saved
directory. The test runs have their own profiles.

For a closer look at the players, run the following three checks separately.
Each captures 22 frames. Use separate result folders to keep the same
camera numbers from overwriting one another.

```powershell
.\Tools\VerifyWindows.ps1 -GameDirectory $game -Check Finalists -HandStudy -ResultFolder Saved\HandStudy
.\Tools\VerifyWindows.ps1 -GameDirectory $game -Check Finalists -EyeStudy -ResultFolder Saved\EyeStudy
.\Tools\VerifyWindows.ps1 -GameDirectory $game -Check Finalists -FitStudy -ResultFolder Saved\FitStudy
```

The hand study follows the service bounce, catch, toss and racket grips.
The eye study follows both blinks from open to closed and back again.
The fit study checks the clothes and equipment through the swing.

### Simulation and rendering tests

- Run `Tests/Run.cmd -ShippingMath` as well to check the fast floating-point
  settings used by the Windows shipping compiler. The clock tests count
  physics ticks at nine refresh rates and play identical tiebreaks with
  and without automatic replays at five fixed rates and a variable rate.
  The same controls must produce the same ball position after each cut.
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
- `Tests/Movement.cmd` measures locomotion. Use `Tests/Movement.cmd -camera`
  to play 100 seeded points per surface with four virtual lenses. It
  measures how quickly the net strap changes speed on screen at 1080p60.
  A turn, bounce or lob that makes the camera jerk raises this number.
  It also counts frames that lose the near feet or the ball. Balls past
  the doubles sidelines have a separate count.
- `Tests/Movement.cmd -final` plays the full Solana set with the Windows
  Shipping math flags, the athlete rig and automatic impact replays.
  Every 120 Hz step checks daylight continuity. During live play it
  tracks both pairs of shoes, the ball and room to swing at contact.
- `Tests/Spacing.cmd` checks input
  spacing. `Tests/Scout.cmd -profiles 2` compares tactics in seeded tiebreaks.
  `Tests/Scout.cmd -drills` evaluates keyboard timing across athletes and levels.
- Run `.\Tools\BenchmarkWindows.ps1 -GameDirectory $game` on a current
  Windows build to time a full rally after 60 warm-up frames. Results
  include mean fps, the reciprocal of the mean time of the slowest 1% of
  frames, frame time percentiles and a CSV in `Saved/Benchmarks`. The
  default is 1920 by 1080 with Balanced and Temporal and a 60 fps cap.
  Compare with `-Quality Performance -Smoothing FXAA -Limit 45`. In
  the CSV, `step` reports the resolution setting for that frame. Zero is
  the requested preset. One and two request 87.5% and 75% of each
  dimension, subject to the 960 by 540 pixel budget floor.
  Use `-SolanaFinal` on its own to time the featured set's first
  point. For a framing check, run `VerifyWindows.ps1` with `-Check Solana`
  at the same width and height. It records three moments in each
  introduction, measures both baselines and checks that the roof
  shadow crosses the service box during the afternoon. The two light
  samples use the same point in the rally.
  `-Limit 0` runs uncapped. Use `-Clip 32`, `36` or `39` for hard, clay
  or grass. Add `-NextPoint` to measure two consecutive points with the
  score change, replay, walk and next serve. Use `-TransitionOnly` instead
  to time just the interval between the call and the next service stance.
  Use `-Clip 44 -Width 2560 -Height 1440 -Quality Performance -Smoothing FXAA -Limit 30`
  to test Match TV. It watches the first point, requests the next one,
  follows both players to the baseline, plays through the return using
  scripted inputs and checks the handoff to the computer.
  `ByView` separates live play, the end of a point, replays, line calls
  and reactions. In the CSV, `microseconds` covers the whole frame.
  `update_us` measures the simulation and scene update on the game
  thread. It excludes the wait for the cap and does not measure total
  GPU time. The crowd figure is the peak reduction in triangles.
  For the clay final with its close-ups, use `-SolanaFinal -ImpactReplay`.
  Repeat with `-SerialPlayers` to keep the same poses and run the vertex
  calculations on the game thread. On machines with four or more physical
  cores the default shares independent sections of each player across
  workers. The two halves of the shorts share an inseam and stay together.
  `PlayersMeanMS` and `PlayersP95MS` summarize the elapsed time for the
  body, clothing and face passes for both players. Use the per-frame
  `body_us`, `clothing_us` and `face_us` columns to inspect individual
  passes. Compare runs on the same adapter and graphics preset.
  Each rendered frame runs two 120 Hz simulation steps. The
  benchmark checks the actual viewport, preset and lower-tier geometry.
  These offscreen timings exclude audio, screenshot writes and display
  synchronisation. The screenshot suite uses its own 30 fps cap.
- `Tools/CaptureWindows.ps1` and `Tools/assemble_film.py` capture and assemble
  footage from the packaged game. They use the match simulation and a
  separate recording directory. The default range of 0 to 15 includes
  match play and replays. Use `-First 16 -Last 23` for eight demonstrations
  from the interactive viewer. Clips 16 to 19 cover the two forehands
  and both backhands. Clips 20 to 23 cover the serve, slice, volley and
  overhead. Use `-First 24 -Last 27` for synchronized comparison shots.
  Clips 28 to 31 pair moving shots with their ordinary equivalents.
  Both sets of comparisons pause at impact. Clips 32 to 41 alternate
  full points with slow replays of reaching shots, attacks and volleys.
  Clips 42 and 43 follow the last two strikes of the long clay rally.
  Use `-First 1 -Last 1 -SolanaFinal` for the opening point of the
  featured exhibition, with its high camera and live score. Add
  `-ImpactReplay` to follow the point with its replay. The default
  recording preset is Native. Use `-Quality Balanced` or
  `-Quality Performance` to match a player's graphics settings.
  `-FrameCap 15` can spread the rendering load over a longer time
  without changing the speed of the finished recording.
  For the Solana point, use `-First 1 -Last 1 -ReplayOnly` to start
  after the last shot and capture the broadcast replay. To record a
  single stroke from this point, use `-First 1 -Last 1 -StrokeCloseUp 2`
  for Rios's return, or use 3 for Vale's one-handed backhand. Add `-CourtOnly`
  for a clean picture. With `-StrokeCloseUp`, use `-ZoomSteps 5` for
  five clicks toward the face, or `-ZoomSteps -6` to include the racket
  at contact. Use `-StrokeCloseUp 2 -Hands` for a grip close-up.
  Add `-NextPoint` to a full point with `-ImpactReplay` to
  include the walk back, next serve and second point.
  Use a separate result folder for each capture.
  The replay extracts have synced audio and no live Contacts.csv.
  Use `-First 44 -Last 44` for the uninterrupted Match TV handoff.
  Keep this two-point capture separate from the Film Room input.
  To record two consecutive points, choose a fresh recording folder and
  use `-First 32 -Last 32 -Routine -NextPoint`. The second point keeps
  the score and camera direction from the first. Use the resulting
  frames and Match.wav together. The Film Room guide indexes a single
  point at a time, so keep this recording separate from its input.
  The sound effects follow the same simulation clock as the video.
  Match and slow-motion clips include `Contacts.csv`. Divide a contact's
  zero-based `tick` by 120 for its time in the video, including slow motion.
  The file includes the original speed, spin, height, distance from the net
  and preparation time. Clip 1 is the full 24-shot clay point.
  For an uninterrupted rally, capture clip 32, 36 or 39 with
  `-Tracking -Routine -CourtOnly -Rate 60`. Use `-FrameCap 30` to limit
  GPU load while rendering. The output still contains 60 distinct frames
  per second for live rallies. Use the same `-Routine` setting on a full
  point and its close-ups so they share the same pre-serve bounce and
  footwork. Pair 1 with 4, 42 and 43, or 32 with 33 through 35.
  Use `-FrameFormat bmp` for uncompressed capture on fast storage. Allow
  up to 8.3 MB per 1080p frame. PNG is the default. Both work with
  `Tools/assemble_film.py` and use the same 44.1 kHz stereo track.
- [Film Room](Tools/FilmRoom/README.md) builds an offline video player from
  the rally and court-level edits. It uses the recorded impact times for
  frame stepping and checks each paired shot before linking the two angles.
  **P** plays the whole collection. **Z** switches angles on a linked shot.
  **R** plays a slow replay and returns to your place in the point. **T**
  switches between player movement and the ball at impact in the measured
  close-ups. **H** hides the controls in fullscreen.

## Source map

| Area | Main files under Source/BreakPoint |
| --- | --- |
| Input, menus, fixed clock, replay | Session.h, MatchClock.h, Menu.h, Review.h, HarbourGameMode.cpp |
| Rules, tournament, practice and persistence | Scoreboard.h, Competition.h, Training.h, CupCheckpoint.h, PlayerRecords.h |
| Player selection and scouting | PlayerSelection.h, PlayerSelectionScreen.cpp, PlayingStyle.h |
| Human and CPU controllers | Tactics.h (`IPlayer`), Roster.h, NetPosition.h, ReceivingPosition.h |
| Shot selection, timing and launch | Tactics.h, ShotIdentity.h, BallStrike.h, ContactAngle.h, ServePath.h, ServeReturn.h |
| Ball, line calls and net | Flight.h, ImpactPrint.h, LineReview.h, CourtMotion.h |
| Movement and contact | Rally.h, DepthKey.h, Interception.h, StrikeZone.h, CourtCoverage.h |
| Split step, running shots and recovery | ReadyStep.h, RunningStroke.h, FootworkState.h, TorsoGuide.h, PoseInertia.h, RecoveryPose.h |
| Shoe contact, cloth and service setup | ShoeRoll.h, FootPlant.h, Footfall.h, ClothMotion.h, ServeBounce.h |
| Animation | StrokePose.h, StrokeTiming.h, SwingArc.h, DeliveryPose.h, ServiceSwing.h, ServeAction.h, Locomotion.h |
| Body rotation | GroundTurn.h, DriveTiming.h, RunningStroke.h, DeliveryPose.h, OverheadPose.h |
| Stroke techniques | ForehandDrive.h, BackhandDrive.h, ArmPath.h, CompactStroke.h, GripClearance.h, DriveStep.h, StrikeZone.h |
| Stroke viewer | StrokeStudio.h, StudioRun.h, StrokeViewer.cpp, ViewerDiagnostics.cpp |
| Point viewer and playable finishes | WatchPoints.h, PointRecorder.h, PointView.h, ShotFocus.h, PlayFinish.h, ReplyStudy.h |
| Match recording and close-ups | MatchFootage.h, ShotPlayback.h, ReelDirector.cpp, AudioTrack.h |
| Swing measurements and replay | RacketTrack.h, PlayerSpace.h, HandLens.h, ReplayStroke.h, StrokeReview.cpp |
| Character presentation | HarbourFace.cpp, HarbourExpression.cpp, FittedStrands.cpp, CourtBody.h, MatchKit.h |
| Facial performance | FinalistBake.cpp, Tools/fit_actions.py, FinalistRig.cpp, StrokeExpression.h, StrokeBreath.h |
| Response to contact | ContactLoad.h, ImpactReaction.h, MuscleLoad.h |
| Gaze and neck | PlayerFocus.h, ContactGaze.h, JawClearance.h, HarbourNeck.cpp, NeckMuscle.h |
| Skin, eyelids and mouth | CourtBrows.cpp, CourtLids.cpp, MouthLight.h, SkinMoisture.h, Tools/AthleteShaders |
| Hands and wrists | FingerArc.h, FreeFingers.h, GripPose.h, TossGrip.h, PalmLight.h, WristTurn.h, WristFit.h |
| Upper body and player replay | MuscleShape.h, SurfaceDirection.h, ShoulderDrape.h, CloseUpLens.h |
| Venues and crowd | Stadium.cpp, VenueDesign.cpp, Grandstand.cpp, StandCast.cpp |
| Court audio | StringImpact.h, StrokeSound.h, ContactAudio.h, MatchMix.h, CourtAcoustics.h, MatchSamples.h |
| Broadcast | Opening.cpp, CameraSpring.h, BaselineLens.h, CourtsideLens.h, MatchLive.cpp, PointHighlight.h, ShotMap.cpp |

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
