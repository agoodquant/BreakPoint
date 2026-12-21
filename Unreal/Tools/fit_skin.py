"""Fit two small, animated skin relief maps per player.

Run with fit_actions.py's local workshop data. The central 1024 pixels
span one half of the face UV sheet. Red and green encode slope, blue is
shelter in compressed folds and alpha is the local change in blood colour.
The maps have no painted directional light. The renderer lights the
creases from the court and scales each region on the recorded shot clock.
"""
from pathlib import Path
import struct
import zlib

import numpy as np
from fit_actions import actions, athlete, fit_actions, players

SIZE = 1024
START = (512, 352)


def write_map(path: Path, data):
    if data.shape != (SIZE, SIZE, 4) or not np.all(np.isfinite(data)):
        raise ValueError('Bad surface field')

    def chunk(name, raw):
        header = struct.pack('>I', len(raw)) + name
        return header + raw + struct.pack('>I', zlib.crc32(name + raw))

    rgba = np.rint(np.clip(data, 0, 255)).astype('u1')
    header = struct.pack('>2I5B', SIZE, SIZE, 8, 6, 0, 0, 0)
    rows = b''.join(b'\x00' + row.tobytes() for row in rgba)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                     chunk(b'IDAT', zlib.compress(rows, 5)) + chunk(b'IEND', b''))


def ease(lo, hi, x):
    t = np.clip((x-lo)/(hi-lo), 0., 1.)
    return t*t*(3.-2.*t)


def region(group, channels):
    raw = np.fromfile(players / 'Regions' / f'T_head_wm{group}.bgra', 'u1')
    texels = raw.reshape(SIZE, SIZE, 4)
    planes = [texels[:, :, 'BGRA'.index(c)] for c in channels]
    return np.maximum.reduce(planes).astype('f')/255.


def blur(a):
    # Two passes of a tent filter at the muscle scale. Accumulate the
    # reference area along with the compressed area across UV splits.
    for _ in range(2):
        for axis in (0, 1):
            strip = a.swapaxes(0, axis)
            ends = np.pad(strip, ((1, 1), (0, 0)), mode='edge')
            a = ((ends[:-2]+2.*strip+ends[2:])*.25).swapaxes(0, axis)
    return a


def compression(v, tri, delta):
    """Smoothed fractional area loss on the actual fitted face."""
    def areas(p):
        a, b, c = p[tri].transpose(1, 0, 2)
        return np.linalg.norm(np.cross(b-a, c-a), axis=1)

    rest = v[:, :3]
    neutral = areas(rest)
    posed = areas(rest+delta)
    loss = np.clip(1.-posed/np.maximum(neutral, 1.e-8), -.32, .39)
    # Sample at triangle centres and spread on a grid of 8-texel cells.
    # No narrow or degenerate triangle can dominate by its vertex count.
    uv = v[tri, 9:11].mean(axis=1)
    xy = (uv*2048.-np.array(START))/8.
    n = SIZE//8
    inside = ((xy >= 0) & (xy < n)).all(axis=1)
    x, y = xy[inside].astype('i4').T
    def scatter(values):
        return blur(np.bincount(y*n+x, values[inside], minlength=n*n).reshape(n, n))

    heat = scatter(loss*neutral)/np.maximum(scatter(neutral), 1.e-6)
    p = np.clip((np.arange(SIZE)+.5)/8.-.5, 0., n-1.0001)
    i = np.floor(p).astype('i4')
    t = p-i
    def expand(data):
        return data[:, i]*(1.-t)+data[:, i+1]*t

    return expand(expand(heat).T).T.astype('f')


class SkinRelief:
    """A continuous height field, sampled by the normal and colour passes."""
    def __init__(self, pressure, noise):
        self.h = np.zeros((SIZE, SIZE), 'f')
        self.shade = np.zeros_like(self.h)
        self.blood = np.zeros_like(self.h)
        self.loss = pressure
        self.noise = noise

    def fold(self, distance, width, mask, size, undercut=.0):
        q = distance/width
        groove = np.exp(-q*q)
        roll = .41*np.exp(-((q-1.81)*.62)**2)
        # Break the lip of a furrow before the trough. The strength at
        # every point follows the local squeeze of this player's skin.
        relief = mask*size*(.82+.5*self.loss+.094*self.noise)
        self.h += relief*(roll-groove)
        self.shade += relief*groove*undercut
        self.blood += mask*(.09*groove+.12*roll)

    def encode(self, boundary):
        dy, dx = np.gradient(self.h*boundary)
        color = boundary*(self.blood+.81*self.loss)*(.91+.11*self.noise)
        return np.stack((128.-dx*260., 128.-dy*260., self.shade*255.*boundary,
                         color*255.), axis=-1)


def fit(slot, shape):
    (v, tri), _ = athlete(slot)
    d = fit_actions(v, shape)
    names = ('Open Blow Stretch Lift Clench Seal Flare Frown Focus Question Delight '
             'Dismay Breath Swallow BraceL BraceR Shift Curl TightenL TightenR '
             'HalfBlink CloseEyes LookUp LookDown').split()
    if len(d) != len(names):
        raise ValueError('Run the 24-action bake before fitting the skin')
    action = dict(zip(names, d))
    # A fitted control should pull the cheek on the same side as the
    # texture lobe. Guard against left/right mirroring at import time.
    for key, side in (('TightenL', 1), ('TightenR', -1)):
        length = np.linalg.norm(action[key], axis=1)
        peak = length > .5*length.max()
        if (length.max() < .16 or side*v[peak, 1].mean() > -1. or
                side*(v[peak, 9].mean()-.5) < .06):
            raise ValueError(f'{slot} has a missing or reversed {key} control')
    # Compound actions in FacialPerformance.h. Evaluate the full field at
    # two load cases. Split upper and lower face activation at run time.
    press = (.78*action['Frown']+.68*action['Clench']+.42*action['Lift']+
             .5*(action['TightenL']+action['TightenR']))
    lift = (.52*action['Question']+.84*action['Focus']+.31*action['Delight']+
            .47*action['Blow']+.23*action['Open'])
    stress = [ease(.0, .22, compression(v, tri, a)) for a in (press, lift)]

    # Different skin tension, age of the folds and asymmetry on each
    # finalist. All frequencies are fixed to the moving skin.
    vale = slot == 'Home'
    rng = np.random.default_rng(1289 if vale else 1943)
    noise = rng.normal(size=(SIZE, SIZE)).astype('f')
    grain = np.clip(blur(noise)*3.4, -2., 2.)
    y, u = (np.indices((SIZE, SIZE), dtype='f')+.5)/2048.
    u -= .25
    y += START[1]/2048.
    edge = (1.-ease(.218, .249, np.abs(u)))*ease(.174, .21, y)*(1.-ease(.631, .67, y))
    phase = .69 if vale else 2.7
    side = np.tanh(196*u)
    x = np.abs(u)+.00049*np.sin(168.*y+phase+side)+.00024*grain
    h = y+.00045*np.sin(213.*u+phase)+.00015*grain
    worn = (1.06 if vale else .83)*(.94+.051*side)
    squeeze = SkinRelief(stress[0], grain)
    rise = SkinRelief(stress[1], grain)

    # Inner brows converge, then move up and out as the player looks
    # after the ball. The little vertical pair has an unequal length.
    brow = region('2_msk_01', 'BA')
    f = h-.302
    path = x-.0132+.21*f-2.12*f*f-.0021*np.sin(54.*f+phase+side)
    root = ease(.253, .291, h)*(1.-ease(.323, .356, h))
    mask = worn*root*(.51+.49*brow)
    squeeze.fold(path, .0037, mask, 1.34, .24)
    squeeze.fold(path-.0086+.086*f, .002, mask*(1.-ease(.292, .334, h)), .56, .19)
    squeeze.fold(path+.0042, .0021, mask*ease(.294, .321, h), .36, .18)
    forehead = np.maximum(region('1_msk_01', 'BA'), region('1_msk_02', 'RG'))
    arc = .47*x*x+.0023*np.sin(63.*x+phase)+.0014*side
    for i, (base, size) in enumerate(((.222, .49), (.242, .87), (.262, .59))):
        waviness = .0016*np.sin(122.*u+.47*i+phase)
        band = (.69+.31*np.cos(53.*u+1.22*i))*worn*forehead
        rise.fold(h-base-arc+waviness, .0026+.00046*i, band, size, .18)

    # The nose compresses on the inside turn. A shallower secondary
    # line runs underneath each lower lid, outside the tear surface.
    root = ease(.012, .029, x)*(1.-ease(.057, .084, x))
    bridge = (.48+.52*region('2_msk_03', 'RG'))*root
    squeeze.fold(h-.379-.478*x+.0011*np.sin(106.*x), .0029, bridge, .67, .165)
    squeeze.fold(h-.367-.43*x, .0022, bridge, .44, .13)
    squeeze.fold(h-.355+.19*x, .0028, 1.-ease(.015, .047, x), .74, .135)
    eyes = region('2_msk_01', 'RG')
    crease = h-.352+2.85*(x-.132)**2
    squeeze.fold(crease, .0028, eyes, .59, .16)
    lids = np.maximum(region('3_msk_01', 'RG'), region('1_msk_01', 'RG'))
    rim = ease(.074, .111, x)*(1.-ease(.161, .191, x))*(.74+.26*lids)
    lower = h-.407+2.83*(x-.124)**2-.001*np.sin(146.*x+phase)
    rise.fold(lower, .0021, rim, .65, .18)
    rise.fold(lower-.0061-.049*(x-.122), .0026, rim, .46, .16)
    rise.fold(lower-.0198+.193*(x-.135), .0054, rim, .94, .15)
    outer = x-.166
    lateral = ease(-.005, .009, outer)*(1.-ease(.021, .061, outer))
    cheek = region('3_msk_02', 'RG')
    for i, (top, slope, size) in enumerate(((.369, -.089, .54), (.379, .19, .97),
                                             (.391, .44, .78), (.398, .721, .54))):
        q = h-top-outer*slope+.0014*np.sin(93.*outer+i*1.68+phase)
        rise.fold(q, .0022, worn*lateral*(.57+.43*cheek), size, .174)

    # Start beside the nostril and curve out around the corner of the
    # mouth. A dimpling cheek raises the outside bank of the same fold.
    nasolabial = region('3_msk_02', 'BA')
    t = np.clip((h-.476)/.145, 0., 1.)
    curve = .074+.047*t+.014*np.sin(3.46*t)+(.0027 if vale else -.0012)
    hollow = x-curve-.0014*np.sin(68.*y+phase+side)
    lip = ease(.464, .49, h)*(1.-ease(.561, .622, h))
    outside = (.46+.54*nasolabial)*lip
    rise.fold(hollow-.008, .0097, outside, 2.94, .068)
    squeeze.fold(hollow, .0043, outside, 1.32, .174)
    corner = ease(.546, .572, h)*(1.-ease(.588, .61, h))
    rise.fold(x-.094-.175*(h-.58), .0029, corner, .78, .174)
    mental = ease(.606, .626, h)*(1.-ease(.641, .666, h))*(1.-ease(.029, .075, x))
    squeeze.h += mental*grain*.228
    lips = region('13_msk_01', 'RGBA')
    lip_line = np.sin(u*1534.+1.65*np.sin(337.*u)+.35*np.sin(78.*h)+.27*grain)
    rise.h += lips*lip_line*.22
    for layer, suffix in ((squeeze, 'Press'), (rise, 'Lift')):
        atlas = layer.encode(edge)
        if np.mean(np.abs(atlas[:, :, :2]-128.) > 127.) > .0002:
            raise ValueError('Skin slope out of range')
        write_map(players / f'{slot}_{suffix}.png', atlas)
        print('Fitted skin relief', slot, suffix, 'active pixels',
              np.count_nonzero(np.abs(atlas[:, :, 2]) > 1.), flush=True)


if __name__ == '__main__':
    face = actions()[0]
    for identity in ('Home', 'Tour07'):
        fit(identity, face)
