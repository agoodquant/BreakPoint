"""Bake the ball and string sound bank for the Windows and replay mixers.

Input: the CC0 "Tennis Ball: Bounce" recording by Joseph Sardin,
https://bigsoundbank.com/tennis-ball-bounce-s0584.html
The authoring step requires NumPy. The game needs only the cooked bank.
"""
import argparse
import hashlib
from pathlib import Path
import struct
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
STRIKES = ((31.572, 35.049, 12.301), (24.787, 29.908, 3.354),
           (26.444, 8.725, 14.007), (33.408, 5.053, 10.486), (15.647, 20.594, 6.713))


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


def strike(raw, seconds, shot, rng):
    # The ball drives a short set of damped modes. Main and cross strings
    # couple to the frame. Each variant changes the spectrum and decay.
    speed = (1.31, 1.19, 1.18, 1.11, .995)[shot]
    x = isolate(raw, seconds, speed)
    air = spectrum(x, (1-low(1200,1))*low(11500))
    x = .705*x+.381*peak(air)
    damp = (1., .92, .91, .79, .71)[shot]
    pitch = rng.uniform(.96,1.051)*(1.06,1.,.98,1.01,.96)[shot]
    body = np.zeros(FRAMES)
    for freq, life, gain in ((154,.018,.44),(218,.009,.33),(437,.012,.38),
                             (513,.023,.28),(593,.017,.17),(841,.009,.21),
                             (954,.011,.14),(1319,.008,.111),(1904,.006,.079)):
        t = np.maximum(CLOCK-rng.uniform(.00018,.00125), 0)
        phase = 2*np.pi*freq*pitch*(t + .00059*(1-np.exp(-t/.003)))
        body += gain*np.sin(phase)*np.exp(-t/(life*damp)) * np.minimum(t/.0007,1)
    weight = (.49, .54, .46, .33, .43)[shot]
    x += weight*body
    # Brushing the felt stretches the noisy part of the strike on spin
    # and slice. A short drop catches less string and has less attack.
    felt = gravel(rng, 9800, (.009, .008, .015, .021, .011)[shot], .97)
    x += (.54,.34,.51,.59,.21)[shot]*felt
    return room(x, rng, (1.08,.98,.95,.81,.72)[shot])


def encode(x, volume):
    x = spectrum(x, 1.-low(43))
    x = peak(np.tanh(peak(x)*1.51))
    x *= np.minimum(CLOCK/.00025,1.)*np.clip((.489-CLOCK)/.053,0.,1.)
    if not np.all(np.isfinite(x)) or np.max(abs(x))<.7:
        raise ValueError('Invalid sample')
    return np.round(x*(24400*volume)).astype('<i2')


def bake(source, output, listen=None):
    field = read_source(source)
    rng = np.random.default_rng(88902)
    sounds = []
    for style, group in enumerate(STRIKES):
        for at in group:
            sounds.append(encode(strike(field, at, style, rng), 1.))
    for surface in range(3):
        for level, group in enumerate(LANDINGS):
            for at in group:
                sounds.append(encode(landing(field, at, surface, rng),
                                     (1., .963, .812)[surface] * (.94 + .03*level)))
    if len(sounds)!=42:
        raise ValueError('Incomplete bank')
    payload = np.stack(sounds).astype('<i2').tobytes()
    output.write_bytes(struct.pack('<4sIII', b'BPA1', RATE, FRAMES, len(sounds))+payload)
    print(output.name, len(sounds), 'takes', len(payload), 'PCM bytes')
    if listen:
        with wave.open(str(listen),'wb') as w:
            w.setparams((1,2,RATE,0,'NONE','NONE'))
            w.writeframes(payload)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('wave', type=Path, help='0584.wav, BWF version')
    cli.add_argument('--out', type=Path, default=BANK)
    cli.add_argument('--listen', type=Path)
    args = cli.parse_args()
    bake(args.wave, args.out, args.listen)
