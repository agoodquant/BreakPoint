# Break Point | Centre Court

## Windows desktop edition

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

The game uses a 120 Hz simulation, GPU shadows, replay, an animated technique preview, day and night sessions, three surfaces, four opponent levels and keyboard or XInput control. Native motion banks are build products. Unity uses a smaller 64-sample set. The two editions have separate renderers and menus.

### Verification

Run the following from PowerShell in the repository root after the native build. The graphics checks initialize a real D3D11 device. The second test uses a hidden window. Neither checks controller hardware or perceived frame pacing.

```powershell
Start-Process -FilePath .\dist\Court\BreakPoint.exe -ArgumentList '--verify' -WindowStyle Hidden -Wait
Start-Process -FilePath .\dist\Court\BreakPoint.exe -ArgumentList '--check-window' -WindowStyle Hidden -Wait
Get-Content .\dist\Court\verify.log, .\dist\Court\window-test.log
foreach ($name in 'Scenarios','Balance','SimulationTest') {
    & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo "/out:dist\$name.exe" Unity\Assets\Scripts\Rally.cs "tests\$name.cs"
    if ($LASTEXITCODE -ne 0) { throw 'Compile failure' }
    & ".\dist\$name.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Simulation failure' }
}
```

The match suite covers 240 combinations of mode, difficulty, surface and technique. Balance compares scripted play down the middle and alternating corners. SimulationTest runs one match per roster entry.

## Portable prototype and Unity project

The portable prototype is also available. The instructions below describe the portable build and the separate Unity port. Unity Editor project integration still requires validation in an installed and licensed editor.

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
- `tools/export.js` converts the original court and two default athletes into Unity mesh data, with 64 pose samples per athlete. The binary resources and metadata are checked in.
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
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /out:dist\SimTest.exe Unity\Assets\Scripts\Rally.cs tests\SimulationTest.cs
& .\dist\SimTest.exe
```

## Open the native project

1. Use Unity Hub to open the Unity subdirectory in Unity 6.3 LTS. The version file targets 6000.3.10f1. Install Windows Build Support for a Windows build. First import requires package resolution.
2. Let HDRP import. Complete the HDRP Wizard project checks and use linear color space. The keyboard code uses the legacy Input Manager. Choose Both or Input Manager (Old) for Active Input Handling if necessary.
3. Choose Break Point > Create centre court. This creates and saves Assets/CentreCourt.unity, the camera, lights, exposure, material and build scene entry. The stadium and players instantiate when Play starts.
4. Press Play and select profiles with the buttons. Enter starts a Quick 7 match against the CPU. Use arrows and Space, X, C or V. Press B to cycle cameras and Escape to return to selection.
5. Use Break Point > Build Windows x64 to create Builds/Windows/BreakPoint.exe. This requires a working editor and build support.

The initial Unity implementation targets a single hard court and a Quick 7 match with fixed default athletes. Stroke Studio, multiple courts, audio, tournament play, local multiplayer, replay and night lighting currently live in the portable game. The Unity editor integration, HDRP resources, native inputs and Windows/macOS player builds remain unverified.

## Production work

The next graphics milestone is a fully rigged original character with authored skin weights, scanned material textures, hand-to-racket constraints, foot planting and motion blending. The sampled meshes here support testing timing and camera composition. A production character pipeline still needs art, animation, optimization and playtesting. Validate one court on the target Windows GPU before expanding the native modes or shipping a Mac build.

Ranking references include the [ATP Top 10 report](https://www.atptour.com/-/media/files/rankings-and-stats/top-10-reports/all-time-top-10-rankings---may-4.pdf) and [ATP rankings history](https://en.wikipedia.org/wiki/ATP_rankings). Engine references include [Unity 6.3](https://unity.com/releases/editor/whats-new/6000.3.10f1) and [render pipeline features](https://docs.unity3d.com/6000.3/Documentation/Manual/render-pipelines-feature-comparison.html).

