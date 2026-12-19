# Hearing the shot

Start a rally. Take a ball with very little preparation, then give yourself
more time on the next one. **F2** controls effects and crowd separately.
The comparison is easiest to hear with the crowd low.

| Key | Stroke | What to listen for |
| --- | --- | --- |
| H | Flat drive | Short crack and the low thump behind it |
| J | Topspin | Denser rolling brush over a rounded impact |
| I | Slice | Thin, bright scrape and relatively little bass |
| L | Lob | Open ring. A defensive lift is quieter than a driven topspin lob |
| K | Drop | Short, damped contact |

Serves have their own attack. The swing through the air is separate.
A miss can play the swing but cannot excite the strings.

## From the racket to the speakers

1. `Rally::Hit` saves the preparation and timing already used by the launch
   solver. Timing includes the penalty for being jammed or blocking a serve.
   `StringImpact` retains these values, the change in velocity, contact
   point, outgoing velocity and spin before flight and recovery affect them.
2. `StrokeSound::Voice` selects the shot family independently of speed.
   Three takes per family vary with the location of contact. The choice
   consumes no gameplay randomness. A replay uses the recorded launch.
3. `StrokeSound::Contact` combines outgoing km/h relative to the stroke
   with the change in velocity. Returning a fast ball can load the strings
   even on a short reply. Readiness combines the turn and timing. Spin
   and the change in rotation drive the amount of string brush.
4. `StrokeSound::Impact` mixes four time-aligned mono layers. Greater
   power strengthens the attack and body. Late contact lets the shorter
   frame sound through and damps the ring. Gain and pitch vary continuously
   alongside these changes. There are no soft/medium/hard sample switches.
5. `SampleRack` sends the single result through the court microphones.
   The renderer and `AudioTrack` recorder share the cue sheet and stereo
   mix. Playback speed and the close microphone affect how replays sound.
   Pausing, seeking and stepping through frames do not retrigger hits.

## Rebuilding the sound bank

The game ships with `Content/Match/Contacts.bin`. No audio authoring
software or network connection is needed to play or compile it.
To edit the recordings, use Python 3.11 with NumPy 1.26 and FFmpeg.
The following recordings are released under
[CC0](https://creativecommons.org/publicdomain/zero/1.0/).

* Get the 48 kHz mono BWF WAV of
  [Tennis ball bounce by Joseph Sardin](https://bigsoundbank.com/tennis-ball-bounce-s0584.html)
  and save it as `0584.wav`.
* Use the shared high-quality MP3 previews in the
  [Tennis pack by jamesdrake89](https://freesound.org/people/jamesdrake89/packs/37011/).
  For example, [the forehand](https://freesound.org/people/jamesdrake89/sounds/662256/)
  uses [this HQ preview](https://cdn.freesound.org/previews/662/662256_4980667-hq.mp3).
  The numbers below identify the exact takes. Save the inputs outside
  the checkout. The tool verifies their SHA-256 hashes before decoding.

```powershell
# Run from Unreal. Put 0584.wav in the same directory as the previews.
$raw = Join-Path $env:TEMP 'BreakPoint-RawAudio'
New-Item -ItemType Directory -Path $raw -Force | Out-Null
foreach ($id in 662256,662257,662263,662264,662265,662267,662268,662269,662270) {
    $path = Join-Path $raw "$id.mp3"
    if (!(Test-Path -LiteralPath $path)) {
        Invoke-WebRequest "https://cdn.freesound.org/previews/662/${id}_4980667-hq.mp3" -OutFile $path
    }
}
python Tools/court_audio.py "$raw/0584.wav" $raw --out "$raw/Contacts.bin"
Get-FileHash -LiteralPath "$raw/Contacts.bin", "Content/Match/Contacts.bin"
```

Omit `--out` to update the game bank. The optional `--listen FILE.wav`
writes the individual layers in file order. They only form complete shots
when mixed by the game. The synthetic fallback in `SoundBank.h` keeps all
six families available if the bank is missing or has an invalid header.

The BPA2 header contains the four magic bytes and three little-endian
32-bit words for sample rate (44100), frames per clip (22050) and count
(102). The clips are mono signed little-endian PCM16. The first 72 store
the core, punch, brush and frame layers in that order. Each has six families
in `Effect` order and three takes per family. Then come 27 bounces ordered
by court, speed and take, followed by three swings through the air.

Run `Tests\Run.cmd`, `Tests\Run.cmd -ShippingMath` and
`Tests\Contact.cmd`. The sound checks include real launches, comparisons
before gain and pitch, peak levels, corrupt headers and replay timing.
For a hands-on check, try **F6** for a rally and **R** after playing a point.
