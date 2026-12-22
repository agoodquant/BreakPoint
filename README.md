# Break Point

## Harbour Club for Windows

**[Download Break Point for Windows x64](https://github.com/agoodquant/BreakPoint/releases/latest/download/BreakPoint-Setup.exe)** ·
[Portable ZIP](https://github.com/agoodquant/BreakPoint/releases/latest/download/BreakPoint-Windows.zip) ·
[Release notes and checksums](https://github.com/agoodquant/BreakPoint/releases/latest)

Run **BreakPoint-Setup.exe** and open **Break Point** from the Start menu.
No Unreal Editor or account is required. The Windows playtest is unsigned.
With the portable ZIP, extract the whole folder before opening **BreakPoint.exe**.
The GitHub source archives are for development. See the
[installer build guide](Unreal/Tools/Installer/README.md) for the release workflow.

Click **Solana Final** or press **F9** at setup to watch Nico Vale and
Pau Rios play a live set on clay. Press **F7** during a rally to play
the next point. **F5** hides the score. Press **Esc** twice during play
to return to your setup.

![Vale recovers from a running forehand as Rios waits across the sunlit clay](Unreal/Docs/SolanaFinal.jpg)

For a close-up, select **Nico Vale** or **Pau Rios** and press **F4**,
then **Q**. Press **F5** to hide the controls or **N** to freeze contact.
During a match, **R** opens the last point. Press **Q** to frame the
hitter, **N** for the next hit or **G** to loop a stroke.
Press **F** or click **Racket** to include the ball and the full racket
at contact. Press **F** again for the face. **H** switches to the hands
in a close-up. Press **H** again to return to your previous angle.
Scroll to zoom or press **Home** to reset the view.

| Nico Vale serving | Pau Rios returning |
| --- | --- |
| ![Vale looks up under the brim of his cap](Unreal/Docs/ValeServe.png) | ![Rios watches the ball on his backhand](Unreal/Docs/RiosReturn.png) |

Both frames come from the Windows game at 1920 × 1080. [Earlier close-ups](Unreal/Docs/Finalists.jpg) show how the facial animation has changed.

Press **Enter** for a match. Move with **W A S D**. Hold **H** to drive,
**J** for topspin, **K** for a drop shot, **L** to lob or **I** for slice.
**F1** shows controls and **F11** switches full screen.

[The current game](Unreal/README.md) runs on Unreal Engine 5.9. It includes
12 original athletes, three stadiums, four CPU levels, local two-player
singles, an eight-player cup and eight training drills. Matches use a
120 Hz ball and footwork simulation, a contact-driven animation rig and
an interactive stroke viewer, automatic highlights, replay controls,
bounce inspection and a shot map. Press **F3** for player selection or
**F4** to step through a stroke. Press **C** to cycle through four views
of the whole swing or **Q** for a close-up. Press **T** to trace the hand
and strings. The overhead diagram shows
the shoulders in green and hips in blue. Press **N** to freeze contact.
Press **B** for two shots by the same athlete or **Tab** to compare
the players in your lineup at the same instant in their swings.

For a live exhibition, press **F7** at setup. Choose **F7** during a
rally to play the next point. **Space** skips the walk back to the line.
To play every point with the same uninterrupted view, open **F2**, set
**Match Pace** to **Continuous** and **Auto Replays** to **Off**, then
start a regular match with **Enter**. A server who moves in after the
toss returns to the original spot for a second serve.

For a 30 Hz display, try **F2** then **F8**. The 30 fps preset uses FXAA
and a 720p court while keeping the menus at display resolution. Press
**F8** again in Settings to undo it during the same session.

Press **F6** in setup to follow seven complete points from six angles.
Tap **W** once to watch a 24-shot clay rally in **Go the distance**.
Use **Q** for a moving camera behind the near baseline and **F5** to hide
the overlay. Press **Z** in Watch Points to see a courtside replay that
slows at impact. **N** follows the next hitter. **Z** takes you back.
Press **Enter** to play the finish yourself, then **R** to try another
reply to the same ball. After making a return, press **B** on the result
to see your shot alongside the original. The [movement guide](Unreal/MOVEMENT.md)
includes the match and coaching references.

In a match, **B** bounces the ball before the toss. Hold a serve key
during the rebound and release in the green zone. For a closer look at
the footwork, the [offline Film Room](Unreal/Tools/FilmRoom/README.md)
can show ankle position, shoulder rotation and racket speed frame by frame.

In an extracted Windows build, open **BreakPoint.exe**. For the editor
and source build see the [Unreal instructions](Unreal/README.md).
The [control sheet](Unreal/PLAY.txt) covers serving, movement, early
turns, net play and the replay controls. Character generation uses the
local MetaHuman Creator data. The project keeps generated character
assets outside Git.

## Earlier Windows editions

The Unity and Direct3D projects remain available for comparison. Their
renderers, save formats and feature sets differ from the current game.

### Serve returns and attacking short balls · Unity HDRP for Windows

Extract the complete BreakPoint-Returns-Windows.zip archive and run BreakPoint-Returns/BreakPoint.exe. Press Enter for a match and F11 for fullscreen. Hold H for a flat serve and release on green. See the [Unity instructions](#unity-windows-edition) for controls and build steps.

The near athlete uses the [Blender character](Art/Court-One.blend), its [custom loader](Unity/Assets/Scripts/BlenderAthlete.cs) and [17-joint rig](Unity/Assets/Scripts/ProfessionalRig.cs). The broadcast camera follows the rally with damped horizontal movement. The pre-match view shows the new athlete with a stadium backdrop. Both athletes use the same joint rig. The far athlete uses the lightweight red kit. Roster choices control gameplay ratings. Neither character represents a specific professional.

See [Blender authoring and credits](tools/blender/README.md) for the current player. See [asset provenance and generation](tools/rig-source.md) for MakeHuman credits and the clip format. Run `node tests/rig.js` to verify vertex weights, atlas rows, triangle indices and racket lengths. Run `BreakPoint.exe -courtSmoke` from its folder to capture menu, contact, rally, surface and angle checks and exit automatically.

## Earlier Direct3D desktop edition

The playable desktop game is a 64-bit Windows application with a C# simulation and a C++ Direct3D 11 renderer. It uses neither a web browser nor an installed game editor. The Unity project shares its C# rally code. The desktop edition is a playable development build with original, stylized athletes. It does not include licensed professional likenesses or captured signature motions.

Extract CentreCourt-Windows.zip and run CentreCourt/BreakPoint.exe. Keep the renderer, shader, ratings and geometry in that directory. The build is unsigned. See [controls and game modes](native/PLAY.txt). Press F1 for controls, T for Stroke Studio, F11 or Alt+Enter to toggle fullscreen (the default) and Enter to play.

### Build Windows x64

Use Windows, Visual Studio 2022 with the Desktop development with C++ workload and Windows SDK, .NET Framework 4.8 and Node.js 20+. Run these commands from the repository root in a Visual Studio x64 developer command prompt.

```bat
node tools\run.js --motion
native\build.cmd
dist\Court\BreakPoint.exe
```

The first step bakes four original athletes, 226 pose samples per athlete and three sets of venue markings. Re-run it after editing the procedural models. No network or npm dependencies are required. The build script uses Visual Studio Community if it runs outside a configured developer prompt.

The game uses a 120 Hz simulation, GPU shadows, replay, an animated technique preview, day and night sessions, three surfaces, four opponent levels and keyboard or XInput control. Native motion banks are build products. Unity and Direct3D share the 226-sample motion layout. The two editions have separate renderers and menus.

### Verification

Run the following from PowerShell in the repository root after the native build. The graphics checks initialize a real D3D11 device. The second test uses a hidden window. Neither checks controller hardware or perceived frame pacing.

```powershell
Start-Process -FilePath .\dist\Court\BreakPoint.exe -ArgumentList '--verify' -WindowStyle Hidden -Wait
Start-Process -FilePath .\dist\Court\BreakPoint.exe -ArgumentList '--check-window' -WindowStyle Hidden -Wait
Get-Content .\dist\Court\verify.log, .\dist\Court\window-test.log
foreach ($name in 'PlayerTests','Scenarios','Balance','SimulationTest','ShotTests','BallTests','StrokeTests','ReturnTests') {
    & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo "/out:dist\$name.exe" Unity\Assets\Scripts\Rally.cs Unity\Assets\Scripts\Players\*.cs "tests\$name.cs"
    if ($LASTEXITCODE -ne 0) { throw 'Compile failure' }
    & ".\dist\$name.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Simulation failure' }
}
```

ReturnTests checks CPU replies across 3,456 opening serves, late blocks, attacks on the rise and limits of reach. StrokeTests checks acceleration, braking, preparation timing, backhand steps, hip and shoulder sequencing, both servers and both baseline halves. The match suite covers 240 combinations of mode, difficulty, surface and technique. Balance compares scripted play down the middle and alternating corners. SimulationTest runs one match per roster entry.

## Portable prototype and Unity project

The portable prototype is also available. The instructions below describe the portable build and the separate Unity port.

### Play the portable game

Open BreakPointChampionship.exe on Windows or open BreakPointChampionship.html in a WebGL 2 browser. The launcher writes its embedded HTML to LocalAppData/BreakPointChampionshipArcade and opens Microsoft Edge in app mode. It falls back to the default browser when Edge is unavailable. The game runs offline.

The selection screen uses 80 men's singles skill profiles. Ratings are subjective estimates for peak-era arcade play. The four original athletes, outfits and motions are independent of those names. No official likenesses, scans, logos or motion captures are included.

Select Stroke Studio to edit either side, then preview the serve, forehand or backhand. Switch camera angle or use half speed to inspect the swing. A serve uses a compact, high-toss or kick delivery. Forehands include a power drive, topspin loop and inside-out whip. Choose a one-handed or two-handed backhand, handedness, footwork and kit.

| Action | Player 1 | Local player 2 |
| --- | --- | --- |
| Move or aim | Arrow keys | WASD |
| Serve or drive | Space | F |
| Slice | X | G |
| Lob | C | H |
| Drop | V | J |

Hold a shot to chase the ball. Steer while holding, and release in the green zone when serving. B switches match cameras. R starts or exits a slow-motion replay during a rally or between points. Escape pauses. A quick match goes to seven, win by two.

## Repository

- `src/` holds the portable prototype. The graphics module contains the WebGL 2 shaders. The athlete module builds the meshes and solves the limb poses. Match handles physics, input, AI and scoring.
- `windows/Launcher.cs` is the small Windows wrapper for the prototype.
- `Unity/` is the native C# project. Its simulation in `Unity/Assets/Scripts/Rally.cs` can run without Unity.
- `tools/export.js` converts the original court and two default athletes into Unity mesh data, with 226 pose samples per athlete. The binary resources and metadata are checked in.
- `tests/` contains simulation and asset checks. Headless tests stub the DOM and GPU. They cannot verify actual browser controls or frame rate.

## Build the portable game

Use Node.js 20 or newer at the repository root. No npm installation is needed. On Windows the build also invokes the .NET Framework 4.x compiler. The optional --html-only switch skips the EXE.

```sh
node build.js
node tools/run.js
node tests/assets.js
```

The build writes to dist/. To regenerate the checked-in meshes after changing the modelling or stroke code, run `node tools/run.js --export` followed by `node tests/assets.js`.

On 64-bit Windows run the C# simulation checks from PowerShell after building.

```powershell
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /out:dist\SimTest.exe Unity\Assets\Scripts\Rally.cs Unity\Assets\Scripts\Players\*.cs tests\SimulationTest.cs
& .\dist\SimTest.exe
```

## Player architecture

The shared model lives under [Unity/Assets/Scripts](Unity/Assets/Scripts).

- [IPlayer](Unity/Assets/Scripts/Players/IPlayer.cs) is the read-only view a renderer needs. It exposes a name, court coordinates and an interpolated pose request.
- [Player](Unity/Assets/Scripts/Players/Player.cs) validates the five ratings and owns per-match state. A new player is created for each side, even if both select the same name.
- [PlayingStyles](Unity/Assets/Scripts/Players/PlayingStyles.cs) keeps the chosen technique independent of the rating profile. The **T** and **Y** keys cycle player one and player two in the setup menu.
- [MotionLibrary](Unity/Assets/Scripts/Players/MotionLibrary.cs) maps stroke phase, handed stroke type, slice, smash and footwork to the frame layout in tools/motions.js. Eleven 17-frame clips plus three 13-frame runs give 226 samples.
- [Rally](Unity/Assets/Scripts/Rally.cs) owns match decisions, physics and scoring. Its tests can run without a graphics device.
- [CentreCourt](Unity/Assets/Scripts/CentreCourt.cs) handles the Unity lifecycle, input, session settings and HUD. [CourtEnvironment](Unity/Assets/Scripts/CourtEnvironment.cs) manages geometry, cameras and lighting. [CourtAudio](Unity/Assets/Scripts/CourtAudio.cs) interprets changes in match state as sounds.

The project includes the MIT-licensed Codebase Design skill from [Matt Pocock's skills repository](https://github.com/mattpocock/skills/tree/dc4eb4d7e5e8c7a6720fb10d7823984ad11b49bf/skills/engineering/codebase-design). Its files and license are in .agents/skills/codebase-design.

## Unity Windows edition

On Windows use a short checkout path so the deepest HDRP shader files remain accessible. Open the Unity folder with Unity 6000.3.10f1. The first import resolves HDRP 17.3 and compiles the shaders. Choose **Break Point > Create centre court** if the scene is missing, then open Assets/CentreCourt.unity and press Play. The project uses the legacy Input Manager. Choose **Break Point > Build Windows x64** to create Builds/Windows/BreakPoint.exe. Keep the executable together with its data folder and Unity runtime libraries.

- Use arrow keys to select players, format, surface, difficulty and session. Press Enter to start.
- F in setup shows the match ball. N toggles true size and visibility assist.
- In setup press T to select a technique. The High toss / One hand style uses a one-handed backhand. Press G to view the forehand, G again for the backhand and G or Esc to return. B changes the angle. Space pauses and A/D steps through the swing. The preview uses a repeatable practice feed.
- Run with WASD before holding a shot key. Holding starts the shoulder turn, commits to a side and guides the final steps. Use A/D to aim. Release to cancel before contact. Local player two runs with the arrows.
- Use A/D or player two's left and right arrows to reposition on the serving half of the baseline. You can still take a small step during the first 30% of the toss. After planting, left and right control aim.
- H drives with light topspin. J hits heavy topspin. K drops, L lobs and I slices.
- Serve with H for flat, J for kick, I for slice, or hold J and I together for kick plus slice.
- Press J and I in either order during the toss. Release both on green.
- Local player two uses arrow keys and the number row.
- 1 flat, 2 topspin, 3 drop, 4 lob, 5 slice. Use 2+4 for a combined serve.
- B changes camera, M toggles audio, F11 toggles fullscreen and Esc pauses. Press Q while paused to leave a match.
- Quick 7 and First to 10 require a two-point lead. Short set uses advantage scoring with a tiebreak at two games apiece.
- Unity PlayerPrefs saves selections, camera, audio, solo wins and longest completed-match rally on the device. No server or database account is required. Matches cannot be resumed after exiting.
- For a rendering check, run the built executable with -courtSmoke -screen-fullscreen 0 -screen-width 1280 -screen-height 720. It writes Exhibition.png, MatchBall.png, Serve.png, Contact.png, Rally.png, ClayNight.png, Grass.png, Angle1.png and Angle2.png beside the executable in a writable build directory and exits after a scripted serve.

### Movement and timing

Free movement accelerates toward a sprint. Holding a return eases the speed limit down over 0.48 seconds. Starting too soon costs court coverage. Waiting until less than 0.44 seconds before predicted contact reduces preparation and pace on drives and topspin. Release and prepare again to change sides. If you get caught moving across a ball within reach, a last-second block can still keep it in play. Assistance remains active during the hold.

[GroundstrokeTurn](Unity/Assets/Scripts/Players/GroundstrokeTurn.cs) controls hip lead, shoulder release and foot timing. A right-handed one-handed backhand steps onto the right foot, extends through contact and brings the left foot level during the follow-through. The rig mirrors this motion for a left-handed athlete. These are procedural animations. The Windows smoke test captures the coil, contact, finish and recovery of both strokes, the backhand from the front and WideStance.png.

### Serve returns and short balls

The CPU adjusts its return position during the toss and waits for contact before moving to intercept. Serve pace, spin, angle and the receiver's movement determine whether the racket can reach the ball.

A rushed swing loses depth, pace, spin and directional control. The shot display shows **LATE BLOCK** for a badly rushed or jammed return. The flight depends on incoming speed, contact height, reach and timing. A ball outside the player's reach still wins the point.

Watch for a high, short reply. Run forward with W and hold H in time to turn. A prepared drive as the ball rises after the bounce gets extra pace and shows **ON THE RISE**. The CPU can use the same opportunity to attack the open court. The Windows smoke test captures CpuReturn.png, LateBlock.png and OnTheRise.png.

### Ball physics

The 67 mm ball falls inside the [ITF Type 2 diameter range](https://www.itftennis.com/media/7221/2026-rules-of-tennis-english.pdf#page=22). MatchBall generates the felt, recessed rubber seam and close-up fibres. Visibility assist enlarges distant shots to keep them readable. N switches to actual scale without changing collision or spin. ShotPhysics supplies the launch preferences. BallMotion predicts an initial velocity and then advances the ball at 120 Hz with gravity, quadratic drag and spin-dependent lift. The [aerodynamics measurements](https://twu.tennis-warehouse.com/learning_center/aerodynamics2.php) inform the drag coefficient. Lift, spin decay, surface friction, wall rebound and rolling resistance are approximations. A 14 mm contact patch radius approximates floor contact against the outside edges of the lines. Visibility assist affects the rendered diameter only.

Scoring locks on the actual first out bounce, second bounce or loss of play. Motion continues until the next toss. The existing single-serve arcade scoring remains in effect. Tests cover net and board deflection, rolling, spin, surface response, line calls, score preservation, match point and all nine shot/serve choices. Run BallTests and ShotTests alongside Scenarios. The Windows smoke test also writes Out.png and AfterOut.png 0.35 simulated seconds apart.

The Unity version uses 226 shared motion samples, a separate rest pose and 80 estimated rating profiles. The native Direct3D edition separately includes Stroke Studio, tournament mode, replay and XInput.

## Production work

The next graphics milestone is a fully rigged original character with authored skin weights, scanned material textures, hand-to-racket constraints, foot planting and motion blending. The sampled meshes here support testing timing and camera composition. A production character pipeline still needs art, animation, optimization and playtesting. Validate one court on the target Windows GPU before expanding the native modes or shipping a Mac build.

Ranking references include the [ATP Top 10 report](https://www.atptour.com/-/media/files/rankings-and-stats/top-10-reports/all-time-top-10-rankings---may-4.pdf) and [ATP rankings history](https://en.wikipedia.org/wiki/ATP_rankings). Engine references include [Unity 6.3](https://unity.com/releases/editor/whats-new/6000.3.10f1) and [render pipeline features](https://docs.unity3d.com/6000.3/Documentation/Manual/render-pipelines-feature-comparison.html).

