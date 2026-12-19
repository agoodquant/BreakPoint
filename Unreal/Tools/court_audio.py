"""Bake the recorded contacts for live tennis and the replay mixer.

The input recordings, download locations and command line are described in
SOUND.md. Only this authoring tool needs NumPy, FFmpeg or the source takes.
"""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess
import wave

import numpy as np


SOURCE = 'eb1af1dbab90826daef8f875e2e84d6e29375447da22e796fa6c8e580167ea1f'
BANK = Path(__file__).resolve().parents[1] / 'Content' / 'Match' / 'Contacts.bin'
RATE = 44100
FRAMES = 22050
FFT = 65536
CLOCK = np.arange(FRAMES) / RATE
FREQ = np.fft.rfftfreq(FFT, 1 / RATE)

# The first two groups of quiet landings are in descending bounce chains.
# The fast landings have a sharper attack. No crowd or speaking is sampled.
LANDINGS = ((16.459, 17.050, 21.294), (1.645, 6.713, 15.647), (3.354, 10.486, 28.068))

# Freesound / jamesdrake89 / pack 37011 (CC0), shared high-quality MP3s.
# Use local inputs and refuse files with a different edit or time base.
TAKES = {
    662256: 'cfe3c100ea580125f1f5103362b27149c06c676983054c874f2163fda343216e',
    662257: 'f1314e108314aec31590d3733276a0abd8901eca2b8804ef00900492c2dc5bec',
    662263: 'd154e00fee6b2fa7c49c9e4a0b8625b0571f9710072cafbf4eeb5ea1fdf56d9b',
    662264: 'd3581a5f14c52281dbb3b6f6c34d5649f3649e235a7792e80be80e8796013a55',
    662265: 'fbc7f32bcb125927005085b72f846b92753b67fda47f760cfd22bcacdb918aad',
    662267: '328425fbd05213f55afc2fc798d97eff9b373dbfd1a3127d584b3999f8e8437a',
    662268: '54da726d0146b1ccb94c15f228496bdec9634de32f582724d829b1a923ed9aab',
    662269: '7a597f652538fe316469ea5fe491d80fe2e1f7a1cb9e813161240bb3e5035c40',
    662270: 'a86b35b016fca65407833a10e254cdaa3611b2ad3cdcfd73e454d4cb8fdad542',
}

# Match the order in SoundBank.h. Each entry points at a real strike.
# For lobs and drops use the lighter string recordings for the pocket,
# supported by a little forehand or slice for the outgoing ball.
SHOTS = (
    ((662264, 3.710), (662265, 3.660), (662264, 11.660)),   # serve
    ((662256, 1.305), (662263, .680), (662256, .775)),      # drive
    ((662256, 1.630), (662263, 2.785), (662263, .130)),     # topspin
    ((662268, 3.965), (662270, 4.525), (662269, 2.695)),    # slice
    ((662257, 3.080), (662257, 4.230), (662257, 7.090)),    # lob
    ((662257, .725), (662257, 1.910), (662257, 3.680)),     # drop
)
SWISHES = (7.260, 9.130, 10.965)


def read_takes(folder, ffmpeg):
    sounds = {}
    for number, digest in TAKES.items():
        path = folder / f'{number}.mp3'
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f'Unexpected recording for Freesound #{number}')
        pcm = subprocess.check_output([str(ffmpeg), '-nostdin', '-v', 'error', '-i', str(path),
                                       '-ac', '1', '-ar', '48000', '-f', 's16le', 'pipe:1'])
        sounds[number] = np.frombuffer(pcm, '<i2').astype(float) / 32768
    return sounds


def read_source(path):
    if hashlib.sha256(path.read_bytes()).hexdigest() != SOURCE:
        raise ValueError('Use the original 48 kHz BWF WAV, number 0584.')
    with wave.open(str(path)) as clip:
        if (clip.getnchannels(), clip.getsampwidth(), clip.getframerate()) != (1, 2, 48000):
            raise ValueError('Expected mono 48 kHz PCM16')
        return np.frombuffer(clip.readframes(clip.getnframes()), '<i2').astype(float) / 32768.


def peak(x):
    return x / max(.00001, np.max(abs(x)))


def spectrum(x, transfer):
    return np.fft.irfft(np.fft.rfft(x, FFT) * transfer, FFT)[:FRAMES]


def low(hz, order=2):
    return (1 + (FREQ / hz)**(2*order)) ** (-.5)


def isolate(raw, seconds, speed):
    # Keep the start of compression. Align the first real pressure wave,
    # rather than the peak, to the animation's impact frame.
    mark = int(seconds*48000)
    shape = raw[mark-720:mark+4400].copy()
    shape -= np.mean(shape[:100])
    start = max(0, np.flatnonzero(abs(shape) > .065*np.max(abs(shape)))[0] - 61)
    phase = CLOCK * 48000 * speed + start
    sample = np.interp(phase, np.arange(len(shape)), shape, right=0)
    sample *= np.clip(CLOCK/.00063, 0, 1) * np.clip((.079-CLOCK)/.052, 0, 1)**2
    return peak(spectrum(sample, (1-low(63, 1))*low(12700, 4)))


def room(signal, rng, strength):
    # Open stadium. Distinct early returns from the walls followed by
    # scattering in staggered seating. The tail stays behind the next step.
    ir = np.zeros(FRAMES)
    for delay, gain in ((.023, .117), (.039, -.105), (.071, .079), (.113, .053), (.169, -.037)):
        n = int((delay+rng.uniform(-.002,.002))*RATE)
        ir[n] = gain
        for k in range(4):
            ir[n+rng.integers(27,251)] += rng.uniform(-.45,.45)*gain
    scatter = rng.normal(size=FRAMES)*np.exp(-CLOCK/.098)
    scatter *= np.clip((CLOCK-.033)/.023, 0, 1)
    ir += scatter * .0074
    transfer = np.fft.rfft(ir, FFT) * low(5100) * (1-low(104))
    return signal + strength*spectrum(signal, transfer)


def gravel(rng, cutoff, life, density):
    t = CLOCK
    noise = rng.normal(size=FRAMES)*(rng.random(FRAMES)<density)
    noise = spectrum(noise, (1-low(470))*low(cutoff))
    return peak(noise * np.minimum(t/.004,1) * np.exp(-t/life))


def landing(raw, seconds, surface, rng):
    x = isolate(raw, seconds, (1., .967, .943)[surface])
    if surface == 1:
        x = .91*x + .058*gravel(rng, 7200, .035, .31)
    elif surface == 2:
        x = .86*x + .034*gravel(rng, 3100, .028, .62)
    x = spectrum(x, low((10800, 7100, 2970)[surface]))
    return room(x, rng, (.74, .65, .54)[surface])


def gate(end, fade):
    x = np.clip((end-CLOCK) / fade, 0., 1.)
    return x*x*(3.-2.*x)


def band(x, lo, hi):
    return spectrum(x, (1-low(lo))*low(hi, 4))


def take(sources, cue, speed=1.):
    number, seconds = cue
    # Trim at the first strong change in pressure near the marked onset.
    start = round(seconds*48000)-640
    cut = sources[number][start:start+8000].copy()
    cut -= np.mean(cut[:150])
    impulse = abs(np.diff(cut[:1200]))
    first = np.flatnonzero(impulse > .17*max(impulse))
    position = max(0, first[0]-52) + CLOCK*48000*speed
    x = np.interp(position, np.arange(len(cut)), cut, right=0)
    x = band(x * gate(.115, .065), 94, 12400)
    return peak(x * np.minimum(CLOCK/.0006, 1))


def modes(rng, notes):
    x = np.zeros(FRAMES)
    tune = rng.uniform(.978, 1.024)
    for hz, life, energy in notes:
        t = np.maximum(CLOCK-rng.uniform(.00023, .00115), 0.)
        phase = 2*np.pi*hz*tune*(t+.0006*(1-np.exp(-t/.0028)))
        x += energy*np.sin(phase)*np.exp(-t/life)*np.minimum(t/.00072, 1)
    return x


def contact(sources, shot, variant):
    """Four synchronous mono layers. Gain and pitch are decided at impact."""
    rng = np.random.default_rng(9912+shot*100+variant)
    served, drive, spin, cut, lob, touch = (shot == k for k in range(6))
    speed = (1.04, 1.02, .974, 1.064, 1.06, 1.11)[shot]
    raw = take(sources, SHOTS[shot][variant], speed)
    if lob or touch:
        support = take(sources, SHOTS[3 if touch else 1][variant], .934)
        raw = peak(raw + (.46 if touch else .35)*support)
    # Preserve the character of the recorded strike across all powers.
    # Keep the lower string modes of the lob and the short edge of a cut.
    colour = (.98, 1., .89, 1.07, .79, .9)[shot]
    core = raw*(.88 if cut else .97)
    core += (.26 if cut else .13)*peak(band(raw, 1850, 10800))
    if spin:
        core = band(core, 121, 6700)
        core += modes(rng, ((255, .016, .25), (544, .015, .18)))
    if lob:
        core = band(core, 85, 3100)
        core += modes(rng, ((213, .020, .28), (478, .036, .23), (646, .024, .12)))
    if cut or touch:
        core = band(core, 270 if cut else 189, 11400 if cut else 6200)

    # Additional low modes and a fast release of the string bed. The drive
    # keeps a short hard attack. A lifting shot has a longer, softer tail.
    thump = modes(rng, ((151*colour, .024, .64), (219*colour, .012, .44),
                        (428*colour, .017, .32), (562*colour, .028, .23),
                        (881*colour, .010, .12), (1590*colour, .006, .075)))
    crack = gravel(rng, 11900, .0023 if drive or served else .0048, .98)
    release = .55*peak(band(raw, 1520, 10020)) + .58*crack
    punch = thump + (1.12, 1.06, .49, .32, .21, .14)[shot]*release
    if spin:
        punch += modes(rng, ((286, .022, .38), (371, .018, .19)))

    # Short grains follow the passage of the felt. Rolling topspin has a
    # lower, denser rasp. A slice carries a much brighter, longer skid.
    lo = (835, 1300, 1080, 2830, 830, 1280)[shot]
    hi = (7900, 8800, 5400, 14200, 5350, 6500)[shot]
    life = (.018, .008, .032, .037, .017, .013)[shot]
    rub = band(rng.normal(size=FRAMES), lo, hi)
    # Vary the pressure over the short scrape without a pitched oscillator.
    env = np.interp(CLOCK, np.arange(180)*.003, rng.uniform(.55, 1., 180))
    grain = np.minimum(CLOCK/.0031, 1.) * np.exp(-CLOCK/life)
    brush = peak(rub * env * grain)
    brush += (.16 if spin or cut else .38)*peak(band(raw, lo, hi))
    if spin or cut:
        # The first few milliseconds are occupied by the pressure wave.
        # Let the felt and string release carry through its falling edge.
        rub_attack = .003 if cut else .008
        brush *= .35 + .65*np.minimum(CLOCK/rub_attack, 1.)
    if spin:
        brush += modes(rng, ((377, .017, .18), (754, .016, .12), (1090, .009, .14)))

    # A blocked return loses the sustained low end. A small, inharmonic
    # clack close to the initial attack survives even against a hard serve.
    edge = modes(rng, ((346, .010, .33), (742, .013, .25),
                       (1273, .009, .30), (2280, .005, .14)))
    edge += .41*peak(band(raw, 390, 3800))*gate(.023, .018)
    edge += .13*gravel(rng, 5800, .006, .69)
    return tuple(encode(room(peak(x), rng, wet), 1.) for x, wet in
                 ((core, 1.08), (punch, 1.15), (brush, .75), (edge, .57)))


def swing(sources, seconds):
    # The game starts a swing 100 ms before contact. Remove low wind noise
    # and taper the isolated air pass to silence at either end.
    start = (seconds-.097)*48000
    source = sources[662267]
    motion = np.interp(CLOCK*48000+start, np.arange(len(source)), source)
    env = np.minimum(CLOCK/.043, 1)*gate(.211, .085)
    return encode(band(motion, 225, 9300)*env, .95)


def encode(x, volume):
    x = spectrum(x, 1.-low(43))
    x = peak(np.tanh(peak(x)*1.51))
    x *= np.minimum(CLOCK/.00025,1.)*np.clip((.489-CLOCK)/.053,0.,1.)
    if not np.all(np.isfinite(x)) or np.max(abs(x))<.7:
        raise ValueError('Invalid sample')
    return np.round(x*(24400*volume)).astype('<i2')


def bounces(field):
    # Exact PCG64 state at the start of the original BPA1 court recordings.
    # Racket edits must never reshuffle the chosen bounce grains or room.
    rng = np.random.Generator(np.random.PCG64(88902))
    state = rng.bit_generator.state
    state['state']['state'] = 32846570851298360092799871711655940085
    state['uinteger'] = 3378696645
    rng.bit_generator.state = state
    for surface in range(3):
        for level, group in enumerate(LANDINGS):
            for at in group:
                yield encode(landing(field, at, surface, rng),
                             (1., .963, .812)[surface] * (.94 + .03*level))


def bake(source, folder, output, ffmpeg, listen=None):
    field = read_source(source)
    sources = read_takes(folder, ffmpeg)
    contacts = [contact(sources, i, take) for i in range(len(SHOTS)) for take in range(3)]
    # Keep indexing in sync with ContactAudio.h. One layer is all 18 takes.
    layers = [sample for group in zip(*contacts) for sample in group]
    sounds = layers + list(bounces(field)) + [swing(sources, s) for s in SWISHES]
    if len(sounds) != 102:
        raise ValueError('Incomplete bank')
    payload = np.stack(sounds).astype('<i2').tobytes()
    output.write_bytes(struct.pack('<4sIII', b'BPA2', RATE, FRAMES, len(sounds))+payload)
    print(output.name, len(sounds), 'layers', len(payload), 'PCM bytes')
    if listen:
        with wave.open(str(listen), 'wb') as w:
            w.setparams((1, 2, RATE, 0, 'NONE', 'NONE'))
            w.writeframes(payload)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('wave', type=Path, help='0584.wav, BWF version')
    cli.add_argument('recordings', type=Path, help='Directory containing the numbered CC0 takes')
    cli.add_argument('--ffmpeg', default='ffmpeg', help='Path to FFmpeg')
    cli.add_argument('--out', type=Path, default=BANK)
    cli.add_argument('--listen', type=Path)
    args = cli.parse_args()
    bake(args.wave, args.recordings, args.out, args.ffmpeg, args.listen)
