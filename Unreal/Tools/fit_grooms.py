"""Prepare individual, game-scale heads and fitted guides inside Blender.

Run after HarbourFaces -TennisGrooms. Only the compact .look and .style files
belong in a packaged game. The reference surface stays in the editor workspace.
"""
from pathlib import Path
import struct
import sys

from mathutils.bvhtree import BVHTree
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cast_geometry import center, eye_frame, orient, parts, unit

saved = Path(__file__).resolve().parents[1] / 'Saved'
salon = saved / 'Salon'
players = saved / 'Players'

# pro, secondary facial proportions, proportion, hairstyle, brow, beard,
# height of the style. All are original blends of the installed source data.
profiles = [
    ('Home',     'Tour04', .11, 'BrushCut',   'Natural',    'Stubble', .52),
    ('Visitor',  'Tour08', .24, '360Waves',   'Thick',      '',        .91),
    ('Tour02',   'Tour10', .61, 'SweptUp',    'Full',       'Stubble', .84),
    ('Tour03',   'Tour04', .74, 'Messy',      'Natural',    'Uneven',  .98),
    ('Tour04',   'Tour10', .28, 'SlickBack',  'Full',       'Full',    .95),
    ('Tour05',   'Home',   .57, 'Casual',     'Thick',      'Stubble', .86),
    ('Tour06',   'Tour09', .21, 'BrushCut',   'Full',       '',        .44),
    ('Tour07',   'Tour08', .37, 'CurlyFade',  'SlightArch', '',        .93),
    ('Tour08',   'Visitor',.19, 'AfroFade',   'Natural',    'Stubble', .91),
    ('Tour09',   'Tour05', .19, 'Coil',       'Full',       'Uneven',  .81),
    ('Tour10',   'Tour02', .09, 'BrushCut',   'Dense',      '',        .55),
    ('Tour11',   'Tour09', .17, 'CoilBuzzCut','Natural',    'Stubble', .87)
]


def head(slot, donor, weight):
    base = parts(slot)
    second = parts(donor)
    for mesh in (base, second):
        orient(mesh)
    for key, (v, triangles) in base.items():
        alternate, other = second[key]
        if not np.array_equal(triangles, other) or not np.allclose(v[:, 9:], alternate[:, 9:]):
            raise ValueError('Need matching surface layout ' + key)
        v[:, :9] = (1-weight)*v[:, :9] + weight*alternate[:, :9]
        v[:, 3:6] = unit(v[:, 3:6])
        n = v[:, 3:6]
        t = v[:, 6:9]
        t[:] = unit(t - n*np.sum(t*n, axis=1, keepdims=True))
    return base


def write_head(path, mesh, tint):
    with path.open('wb') as data:
        data.write(struct.pack('<ii', 2, len(mesh)))
        for name, (v, f) in mesh.items():
            label = name.encode('ascii') + b'\0'
            data.write(struct.pack('<i', len(label)) + label)
            data.write(struct.pack('<ii', len(v), len(f)))
            data.write(v.astype('<f4').tobytes())
            data.write(f.astype('<i4').tobytes())
            if name.startswith('head_'):
                data.write(tint.tobytes())


def surface(label):
    with (salon / (label + '.ref')).open('rb') as data:
        n, m = struct.unpack('<ii', data.read(8))
        vertices = np.frombuffer(data.read(n*20), '<f4').reshape(-1, 5)
        faces = np.frombuffer(data.read(m*12), '<i4').reshape(-1, 3)
        return vertices, faces


def curves(asset):
    with (salon / (asset + '.guide')).open('rb') as data:
        n, k = struct.unpack('<ii', data.read(8))
        return np.frombuffer(data.read(n*k*12), '<f4').reshape(n, k, 3).copy()

def frame(v):
    a, b, c = (v[:, i] for i in range(3))
    tangent = unit(b-a)
    normal = unit(np.cross(tangent, c-a))
    return np.stack((tangent, np.cross(normal, tangent), normal), axis=1)


def weights(tri, roots):
    a, b, c = (tri[:, i] for i in range(3))
    u, v, d = b-a, c-a, roots-a
    def dot(x, y):
        return np.sum(x*y, axis=1)
    uu, vv, uv = dot(u, u), dot(v, v), dot(u, v)
    ud, vd = dot(u, d), dot(v, d)
    det = np.maximum(1.e-12, uu*vv-uv*uv)
    x, y = (vv*ud-uv*vd)/det, (uu*vd-uv*ud)/det
    return np.stack((1-x-y, x, y), axis=1)


class Reference:
    def __init__(self):
        base = next(iter(parts('Home').values()))[0]
        self.cache = {}
        self.meshes = {}
        self.base = base

    def load_shape(self, label):
        if label in self.meshes:
            return self.meshes[label]
        source, faces = surface(label)
        base = self.base
        lookup = {tuple(uv): i for i, uv in enumerate(base[:, 9:].round(6))}
        from mathutils.kdtree import KDTree
        tree = KDTree(len(base))
        for i, (u, v) in enumerate(base[:, 9:]):
            tree.insert((u, v, 0), i)
        tree.balance()
        match = []
        distances = []
        for u, v in source[:, 3:].round(6):
            index = lookup.get((u, v))
            if index is None:
                _, index, distance = tree.find((u, v, 0))
                distances.append(distance)
            match.append(index)
        print('Reference', label, len(source), 'points. Largest UV adjustment', max(distances, default=0), flush=True)
        bvh = BVHTree.FromPolygons(source[:, :3].tolist(), faces.tolist(), all_triangles=True)
        self.meshes[label] = (bvh, faces, source[faces, :3], np.array(match))
        return self.meshes[label]

    def bind(self, name):
        if name not in self.cache:
            guides = curves(name)
            if name in ('Hair_S_Coil', 'Hair_S_BrushCut'):
                label = 'Surface'
            elif name in ('Hair_S_CoilBuzzCut','Eyebrows_M_Natural','Eyebrows_M_SlightArch','Eyebrows_M_Thick'):
                label = 'Legacy1'
            else:
                label = 'Legacy2'
            bvh, faces, tri, match = self.load_shape(label)
            # The installed reference and coiffure are expressed in centimetres.
            found = [bvh.find_nearest(tuple(p)) for p in guides[:, 0]]
            roots, _, ids, distances = zip(*found)
            roots = np.asarray(roots, dtype='f')
            triangles = faces[np.asarray(ids)]
            original = tri[np.asarray(ids)]
            bary = weights(original, roots)
            radius = np.asarray(distances, dtype='f')
            error90 = np.percentile(radius, 90)
            print('Groom binding', name, len(guides), 'roots. p90 %.3f cm' % error90, flush=True)
            if error90 > 1.65:
                raise ValueError('Incompatible bind surface ' + name)
            # The fibre follows its local triangle through changes to brow,
            # cheekbone and cranium. Preserve the strand length independently.
            coords = (guides-roots[:, None]) @ frame(original).transpose(0, 2, 1)
            self.cache[name] = match[triangles], bary, coords, radius
        return self.cache[name]

    def style(self, v, name, kind, amount, seed):
        ids, bary, coords, radii = self.bind(name)
        root = np.einsum('ij,ijk->ik', bary, v[ids, :3])
        normal = unit(np.einsum('ij,ijk->ik', bary, v[ids, 3:6]))
        displacement = coords @ frame(v[ids, :3])
        # Restrict the longest locks under a visor or band. Pull the roots
        # in slightly so interpolation never shows floating hair at the skin.
        points = root[:, None]+displacement*amount
        points[:, 0] = root-normal*(.012 if kind else .047)
        if kind:
            # Keep stubble rooted on the cheeks and away from the lips.
            points[:, 1:] += normal[:, None]*(.018 if kind==1 else .005)
        else:
            points[:, 1:] += normal[:, None]*.045
        selected = (radii<1.42) & (np.linalg.norm(points[:, -1]-points[:, 0], axis=-1)>.022)
        if not kind and amount<.6:
            selected &= root[:, 2]<6.4
        if not kind and seed in (1, 5, 11):
            # Press the hair flat at the band rather than cutting a strip out.
            ang = np.arctan2(root[:, 1], root[:, 0])
            mid = 3.91+1.17*np.cos(ang)+.116*np.sin(4*ang)
            influence = np.clip((2.6-np.abs(root[:, 2]-mid))/1.53, 0, 1)
            points += (root[:, None]-points)*influence[:, None, None]*.92
        mask = np.zeros(len(v), dtype='f')
        np.add.at(mask, ids[selected], bary[selected])
        indices = np.flatnonzero(selected)
        np.random.default_rng(67+seed+kind).shuffle(indices)
        upper = [16384, 3300, 7950, 2300][kind]
        indices = indices[:upper]
        if not len(indices):
            raise ValueError('Empty guide set ' + name)
        # 1/512 cm coordinates and one normal per strand. No editor groom,
        # rig or skeletal data is required for runtime strand drawing.
        packed = np.concatenate((normal[indices, None]*32, points[indices]), axis=1)
        packed = (packed*512).round().clip(-32767, 32767).astype('<i2')
        header = struct.pack('<III', kind, len(packed), packed.shape[1]-1)
        return header+packed.tobytes(), mask


def scalp(roots, faces):
    # Filter the root histogram along the surface, respecting the hairline.
    i, j = faces.ravel(), np.roll(faces, 1, axis=1).ravel()
    nc = np.maximum(1, np.bincount(i, minlength=len(roots)))
    cover = np.clip(roots*1.25, 0, 1)
    for _ in range(2):
        cover = cover*.53 + .47*np.bincount(i, weights=cover[j], minlength=len(roots))/nc
    return np.clip(cover*293, 0, 255).astype('u1')


def skin_groom(v, faces, beard, brows, roots, stache):
    # Density is per square centimetre, independent of the varying triangle
    # resolution at the cheeks and upper lip. Two diffusion passes let each
    # short hair cover its footprint without marching dots in the distance.
    a, b, c = (v[faces[:, k], :3] for k in range(3))
    area = np.linalg.norm(np.cross(b-a, c-a), axis=-1)/6
    i, j = faces.ravel(), np.roll(faces, 1, axis=1).ravel()
    patch = np.bincount(i, weights=np.repeat(area,3), minlength=len(v))
    divisor = np.maximum(1, np.bincount(i, minlength=len(v)))
    def coverage(hairs, density, passes):
        raw = np.minimum(1., hairs/np.maximum(patch*density,.42))
        for _ in range(passes):
            raw = .38*raw + .62*np.bincount(i, weights=raw[j], minlength=len(v))/divisor
        return np.clip(raw*1.24, 0, 1)
    tint = np.zeros((len(v),3))
    tint[:,0] = .68*coverage(brows, 79., 3)
    if beard:
        depth = {'Stubble':.236, 'Full':.895, 'Uneven':.725}[beard]
        # Combine beard and moustache in linear space, then antialias the
        # transition from the lips and the sideburns separately.
        tint[:,1] = depth*coverage(roots, 79, 4)
        tint[:,2] = min(.95,depth*1.06)*coverage(stache, 105, 2)
    return np.rint(tint*255).astype('u1')


def run(select):
    studio = Reference()
    for identity, (slot, other, w, hair, brow, beard, volume) in enumerate(profiles):
        if select and slot not in select:
            continue
        mesh = head(slot, other, w)
        v, triangles = next(iter(mesh.values()))
        strands, roots = studio.style(v, 'Hair_S_'+hair, 0, volume, identity)
        brow_guides, brows = studio.style(v, 'Eyebrows_M_'+brow, 1, .80, identity)
        groups = [strands, brow_guides]
        lower_mask = upper_mask = None
        if beard:
            lower = .88 if beard=='Full' else .83
            lower_guides, lower_mask = studio.style(v, 'Beard_S_'+beard, 2, lower, identity)
            label = 'Full' if beard=='Full' else 'Stubble'
            upper_guides, upper_mask = studio.style(v, 'Mustache_S_'+label, 3, lower*.86, identity)
            if beard != 'Stubble':
                groups.extend([lower_guides, upper_guides])
        tint = skin_groom(v, triangles, beard, brows, lower_mask, upper_mask)
        with (players / (slot+'.style')).open('wb') as output:
            output.write(struct.pack('<III', 1, len(v), len(groups)))
            output.write(scalp(roots, triangles).tobytes())
            for section in groups:
                output.write(section)
        write_head(players / (slot+'.look'), mesh, tint)
        print('Fitted', slot, hair, brow, beard or 'clean', flush=True)


if __name__ == '__main__':
    run(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
