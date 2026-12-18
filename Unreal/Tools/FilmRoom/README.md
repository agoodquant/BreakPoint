# Film Room

Film Room is an offline video player for the Unreal match recorder. Open
`FilmRoom.html` beside its two movies. No server or network connection is
needed. Play a chapter with **Space** or watch the collection with **P**.
The chapters share one video stream, so the sound continues through a cut.

- Select a shot number or press **N** to pause on a hit. Press **Z** to
  see the closest linked shot from the other camera. Press **Space** to
  continue from that frame.
- In Court level, press **R** to play a linked shot in slow motion from
  the beginning of the stroke. Playback returns to the same moment at
  the end of the replay. Press **R** again to return early.
- Select **Go the distance** in Court level. Press **4** for Vale’s block
  and **5** for Rios’s winner. Each has a linked slow-motion view.
- The arrow keys step one frame. Hold **Shift** to step six. **F** toggles
  fullscreen with controls. **H** fills the screen with the picture.
  Move the mouse and click **Show controls** or press **H** to bring the
  controls back. **?** shows the other shortcuts.

## Study the player

On the Slow motion tab, choose **Movement** or press **T** to switch
between the player at the displayed instant and the ball at impact.
Step through a backhand with the right arrow. Watch the lead ankle change
as the racket finishes. On the last two forehands, compare the shoulder
turn and string speed at contact.

The racket reading follows the centre of the strings in three dimensions.
A positive path angle means it is moving upwards. Shoulder / hip gives
the difference between the rotations of the chest and pelvis. Run speed
follows horizontal player velocity. Hip height is measured midway between
the hips. Foot lead compares the two ankles along the length of the court.
A difference of less than 2 cm after rounding displays as level.

In The second volley the movement stays with Reid through both hits.
The ball tab follows whoever last struck it.

## Rebuild the two collections

Start in the Unreal directory. Use a fresh recording folder on a disk with
enough room for all of the frames. At 1600 × 900 the raw BMP sequences
can take over 40 GB. PNGs are smaller and take longer to save.

These PowerShell commands use the packaged Windows game, Blender 4.5,
Python 3.10 or later, and FFmpeg on the command path. Set the first two
paths to the game and a fresh working directory. The recordings are
isolated from your normal save.

```powershell
$game = (Resolve-Path '..\..\BreakPoint-Windows').Path
$work = Join-Path $PWD 'Saved\FilmRoom'
$movies = Join-Path $work 'Movies'
$logs = Join-Path $work 'Saved\Film'
$points = @(32, 36, 39, 1)
$close = @(3, 4, 6, 41, 33, 34, 35, 37, 38, 40, 42, 43)
New-Item -ItemType Directory -Path $movies -ErrorAction Stop | Out-Null
foreach ($clip in ($points + $close)) {
    .\Tools\CaptureWindows.ps1 -GameDirectory $game -ResultFolder $work -First $clip -Last $clip `
        -Width 1600 -Height 900 -Rate 60 -FrameCap 12 -Routine -Tracking:($clip -eq 32) -CourtOnly:($clip -ne 39)
}
blender --background --factory-startup --python-exit-code 1 --python Tools/assemble_film.py -- $logs "$movies\CourtLevel.mp4" 60 @points
blender --background --factory-startup --python-exit-code 1 --python Tools/assemble_film.py -- $logs "$movies\FollowThrough.mp4" 60 @close
.\Tools\FilmRoom\Measure.cmd "$work\Movement.csv"
if ($LASTEXITCODE) { throw "Could not export player movement" }
python Tools/FilmRoom/build.py $logs $movies --motion "$work\Movement.csv"
```

The optional **Measure.cmd** step uses Visual Studio C++ 2022 and
`Content/Match/Player.bin` in the game project. Use the source revision
that produced the recordings. The exporter repeats each point with the
same controls and the shipping math settings. It evaluates the rendered
pose at every frame, including fractional steps at one third speed.
The builder checks the frame count, featured player, strike frame, launch
speed, ball height and spin against the logs. Omit both this step and
`--motion` to build a player with ball readings alone.

The export keeps both 60 fps edits in chapter order. Each recording
folder supplies `Frames.txt`, `Match.wav`, `Contacts.csv` and a numbered frame
sequence. If the movies have already been assembled, only the two text
files per chapter and the movies are needed for the final command.
Use `--ffmpeg` to provide a specific executable. The builder writes a new
`FilmRoom.html` and refuses to overwrite an existing copy.

## Editing notes and cuts

The keys of `RALLIES` and `FEATURED` in `build.py` specify the movie order.
Each rally lists five shot numbers and a thumbnail shot. Slow-motion clips
specify a featured shot. Their five offsets in `guide.json` are video frames
relative to contact. In the text, `{23[speed]}` inserts the outgoing speed
of shot 23 in km/h. Frame times, shot speeds, spin, height and distance
to the net all come from the recorder. Editorial descriptions should be
reviewed whenever gameplay changes.

`ANGLES` maps a full point and a shot number to a second recording. Every
field of the strike record except the local video clock must match. This
also handles two hits in a single close-up. The frame stepping and loop
controls use integer frame numbers at 60 Hz.

Run `python Tests/FilmRoomTest.py` for the log checks. They use temporary
test data and do not require Unreal, FFmpeg or the recordings. The optional
archive of older builds distributed with the desktop preview is independent
of these two collections.
