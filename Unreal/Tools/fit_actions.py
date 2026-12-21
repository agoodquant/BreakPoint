"""Fit the editor's local action samples to two blended performance meshes.

The .act files contain sparse, eye-relative position and normal changes.
Only the samples for the two finalists go into the game, never Actions.tmp.
"""
from pathlib import Path
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cast_geometry import players, orient, unit


def athlete(slot):
    mesh = {}
    with (players / (slot + '.look')).open('rb') as source:
        version, count = struct.unpack('<II', source.read(8))
        if version != 2 or count != 4:
            raise ValueError('Run the head and hair fitting pass before fitting expressions.')
        for _ in range(count):
            size, = struct.unpack('<I', source.read(4))
            name = source.read(size).rstrip(b'\0').decode('ascii')
            n, m = struct.unpack('<II', source.read(8))
            vertices = np.fromfile(source, '<f4', n*11).reshape(n, 11)
            triangles = np.fromfile(source, '<i4', m*3).reshape(m, 3)
            if name.startswith('head_'):
                source.seek(n*3, 1)
            mesh[name] = vertices, triangles
        if source.read(1):
            raise ValueError('Unexpected data after head mesh')
    orient(mesh)
    return [next(value for key, value in mesh.items() if key.startswith(k)) for k in ('head_', 'teeth_')]


def actions():
    with (players / 'Actions.tmp').open('rb') as src:
        version, count = struct.unpack('<II', src.read(8))
        if version != 1 or not 1 <= count <= 32:
            raise ValueError('Unrecognized action format')
        shapes = []
        for _ in range(2):
            n, m = struct.unpack('<II', src.read(8))
            points = np.fromfile(src, '<f4', n*3).reshape(n, 3)
            layout = np.fromfile(src, [('index', '<i4'), ('uv', '<f4', 2)], m)
            deltas = np.fromfile(src, '<f4', count*n*3).reshape(count, n, 3)
            shapes.append((points, layout['index'], layout['uv'], deltas))
        if src.read(1):
            raise ValueError('Unexpected data after actions')
    return shapes


def align(model, target):
    # Use a single similarity, allowing the source rig to be either
    # left or right handed. Individual proportions are fitted below.
    a, b = model.mean(axis=0), target.mean(axis=0)
    x, y = model-a, target-b
    u, s, vt = np.linalg.svd(x.T @ y)
    frame = (u @ vt) * (s.sum()/np.square(x).sum())
    return frame, b - a @ frame


def map_uv(uv, uv_atlas):
    # Locate UVs by their floating-point coordinates, not by imported
    # vertex order. A wedge on either side of a seam is equally valid.
    def keys(x):
        u, v = np.rint(x*32768).astype(np.int64).T
        return u*65536+v

    packed = keys(uv_atlas)
    order = np.argsort(packed)
    packed = packed[order]
    def try_flip(coords):
        q = keys(coords)
        idx = np.searchsorted(packed, q).clip(max=len(order)-1)
        return (packed[idx]==q).sum(), coords, order[idx]

    other = uv.copy()
    other[:, 1] = 1.-other[:, 1]
    hits, coords, links = max(try_flip(uv), try_flip(other), key=lambda test: test[0])
    distance = np.linalg.norm(uv_atlas[links]-coords, axis=1)
    print('Exact wedge matches', hits, '/', len(links), 'refine', (distance > 1.e-6).sum())
    if hits < len(links)*.89:
        raise ValueError('Incompatible UV atlas')
    for i in np.flatnonzero(distance > 1.e-6):
        d = uv_atlas-coords[i]
        links[i] = np.argmin(np.einsum('ij,ij->i', d, d))
    return links


def fit_actions(v, original):
    points, indices, uv, shapes = original
    key = indices[map_uv(v[:, 9:], uv)]
    rest = v[:, :3]
    unique, first, common = np.unique(rest, axis=0, return_index=True, return_inverse=True)
    if len(unique) != len(points) or len(np.unique(key)) != len(points):
        raise ValueError('The head and the installed rig have different topology')
    # Share a position at a UV split, even for the tiny coincident wedges
    # inside the molars. All teeth and skin use the same physical units.
    key = key[first][common.reshape(-1)]
    source = points[key]
    frame, offset = align(source, rest)
    delta = shapes[:, key] @ frame
    if len(rest) < 5000:
        return delta

    # The landmarks are distributed in centimetres instead of vertices.
    # Estimate the derivative of the fitted displacement field in a soft
    # neighbourhood. This keeps a broad cheek or a fuller lip local, and
    # shares one jaw motion across the boundary of the lower lip.
    ref = source @ frame+offset
    if np.percentile(np.linalg.norm(ref-rest, axis=1), 90) > 1.5:
        raise ValueError('Check fitted head scale and orientation')
    _, anchors = np.unique(np.rint(ref/1.4), axis=0, return_index=True)
    src = ref[anchors]
    change = (rest-ref)[anchors]
    spread = 1.63**2
    for start in range(0, len(rest), 512):
        rows = slice(start, start+512)
        relative = src[None, :, :]-ref[rows, None, :]
        w = np.exp(-.5*np.einsum('ijk,ijk->ij', relative, relative)/spread)
        w /= w.sum(axis=1, keepdims=True)
        r = w[..., None]*relative
        covariance = r.transpose(0, 2, 1) @ change-r.sum(axis=1)[:, :, None]*(w@change)[:, None, :]
        gradient = np.clip(covariance/spread, -.19, .19)
        delta[:, rows] += .75*np.einsum('ijk,jkl->ijl', delta[:, rows], gradient)
    if delta[0, :, 2].min() > -.5 or delta[7, :, 2].min() > -.21:
        raise ValueError('The jaw and brow did not respond')
    return delta


def visor_strip(head):
    """Fitted underside of the cap used by HarbourCap.cpp, without the stitched ribs."""
    skull = head[head[:, 2] >= 2.78]
    front, back = skull[:, 0].max(), skull[:, 0].min()
    half = (front - back) * .5 + .58
    width = np.abs(skull[:, 1]).max() + .54
    for u in np.linspace(-1., 1., 33):
        c, s = np.cos(1.216*u), np.sin(1.216*u)
        q = np.clip((c - .04)/.90, 0., 1.)
        x = (front + back) * .5 + half*c - .55
        hem = 2.75 + .94*c + .36*c*c + .39*q*q*(3.-2.*q)
        z = hem + .23 - .08*s*s - .34
        yield (x, (width-.09)*s, z)
        yield (x + 1.25 + 6.38*np.sqrt(1.-abs(u)**5), (width+.69)*s, z-.045-1.18*s*s)


def visibility(v, faces, offset, normals, hat, sample=None):
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    # Cosine-weighted visibility anchored to the fitted skin, sampled just
    # off neutral so the wet lip borders can come apart. Keep two radii:
    # a near crease and the softer overall shape under the jaw and peak.
    rest = v[:, :3]+offset
    triangles = faces.tolist()
    points = rest.tolist()
    if hat:
        points.extend(visor_strip(rest))
        for k in range(len(rest)+2, len(points), 2):
            triangles.extend([[k-2, k-1, k], [k, k-1, k+1]])
    mesh = BVHTree.FromPolygons(points, triangles, all_triangles=True)
    n = 72
    p = (np.arange(n)+.5)/n
    t = np.arange(n)*2.39996323
    rays = [Vector(row) for row in np.stack([np.sqrt(p)*np.cos(t), np.sqrt(p)*np.sin(t),
                                               np.sqrt(1-p)], axis=1)]
    up = Vector((0, 0, 1))
    result = np.zeros((len(v), 2))
    for i in (range(len(v)) if sample is None else sample):
        normal = Vector(normals[i])
        if normal.length < .1:
            continue
        origin = Vector(rest[i])+normal*.013
        rotate = up.rotation_difference(normal)
        for ray in rays:
            distance = mesh.ray_cast(origin, rotate @ ray, 13.)[3]
            if distance is not None:
                result[i, 0] += max(0., 1.-distance/1.33)
                result[i, 1] += 1.-distance/13.
    _, group = np.unique(rest, axis=0, return_inverse=True)
    group = group.reshape(-1)
    a = group[faces.ravel()]
    b = np.roll(faces, 1, axis=1).ravel()
    for _ in range(2):
        coverage = np.maximum(1, np.bincount(a))
        for row in result.T:
            row[:] = .63*row+.37*(np.bincount(a, weights=row[b])/coverage)[group]
    return np.rint(result*255./n).astype('u1')


def smooth_normals(v, tri, shared):
    a, b, c = (v[t] for t in tri.T)
    raw = np.cross(c-a, b-a)
    indices = shared[tri.ravel()]
    out = np.stack([np.bincount(indices, np.repeat(x, 3), minlength=len(v))
                    for x in raw.T], axis=1)
    return unit(out[shared])


def eyelid_light(v, tri, d, hat, output):
    # Covered skin emerges from the fold as it travels over the globe.
    # Recast both visibility radii on the moving surface, using the same
    # posed normals as the runtime. Keep the transition inside the orbit.
    opening = .31*d[0]
    neutral = visibility(v, tri, opening, v[:, 3:6], hat)
    output.write(struct.pack('<I', len(neutral)))
    output.write(neutral.tobytes())

    def edge(distance, radius, feather):
        x = np.clip((radius-distance)/feather, 0., 1.)
        return x*x*(3.-2.*x)

    s = np.abs(v[:, 9]-.5)
    y = v[:, 10]
    w = edge(np.abs(s-.121), .054, .014)*edge(np.abs(y-.374), .06, .022)
    w *= v[:, 0] > 7.5
    # Give the two vertex smoothing passes a border beyond the falloff.
    sample = np.flatnonzero((s > .04) & (s < .21) & (y > .26) & (y < .49))
    shared = np.unique(v[:, :3], axis=0, return_inverse=True)[1].reshape(-1)
    rest = smooth_normals(v[:, :3], tri, shared)
    layers = []
    for delta in d[20:22]:
        slope = smooth_normals(v[:, :3]+delta, tri, shared)-rest
        normals = unit(v[:, 3:6]+slope)
        pose = visibility(v, tri, opening+delta, normals, hat, sample)
        mix = neutral+w[:, None]*(pose.astype(float)-neutral)
        layers.append(np.rint(mix).astype('u1'))
    moving = np.flatnonzero(np.any((layers[0] != neutral) | (layers[1] != neutral), axis=1))
    if len(moving) < 100 or len(v) > 65535:
        raise ValueError('Check moving eyelid illumination and fitted skin topology')
    records = np.empty(len(moving), dtype=[('index', '<u2'), ('half', 'u1', 2), ('closed', 'u1', 2)])
    records['index'] = moving
    records['half'] = layers[0][moving]
    records['closed'] = layers[1][moving]
    output.write(struct.pack('<I', len(records)))
    output.write(records.tobytes())
    print('Baked two eyelid lighting poses for', len(records), 'wedges', flush=True)


def encode(output, v, tri, actions):
    # Update the lighting as well as the silhouette. Compute the *change*
    # of the angle, preserving the artist's original neutral normals.
    count = len(v)
    output.write(struct.pack('<I', count))
    rest = v[:, :3]
    shared = np.unique(rest, axis=0, return_inverse=True)[1].reshape(-1)
    normal = smooth_normals(rest, tri, shared)
    dtype = np.dtype([('i', '<u2'), ('d', '<i2', 6)])
    for action in actions:
        changed = smooth_normals(rest+action, tri, shared)-normal
        # One vector per affected vertex. 1/8192 cm for positions, 1/16384
        # for normals, so even fine movements stay continuous in slow motion.
        packed = np.concatenate([action*8192., changed*16384.], axis=1)
        if not np.all(np.isfinite(packed)) or np.abs(packed).max() >= 32767.5:
            raise ValueError('Out-of-range corrective')
        indices = np.flatnonzero((np.abs(action).max(1) > .0009) |
                                 (np.abs(changed).max(1) > .0025))
        data = np.empty(len(indices), dtype=dtype)
        data['i'] = indices
        data['d'] = np.rint(packed[indices]).astype('<i2')
        output.write(struct.pack('<I', len(indices)))
        output.write(data.tobytes())


def fit(slot, samples):
    from io import BytesIO
    out = BytesIO()
    if any(len(shape[3]) != 24 for shape in samples):
        raise ValueError('Re-export the 24 finalist actions, including the eyelid poses.')
    out.write(struct.pack('<II', 0x32435441, len(samples[0][3])))
    for i, ((vertices, faces), shape) in enumerate(zip(athlete(slot), samples)):
        d = fit_actions(vertices, shape)
        if i == 0:
            eyelid_light(vertices, faces, d, slot == 'Home', out)
        encode(out, vertices, faces, d)
    path = players/(slot+'.act')
    path.write_bytes(out.getvalue())
    print('Fitted', slot, 'expression data,', path.stat().st_size, 'bytes', flush=True)


if __name__ == '__main__':
    samples = actions()
    for player in ('Home', 'Tour07'):
        fit(player, samples)
