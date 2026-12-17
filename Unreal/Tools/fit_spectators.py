"""Build fitted crowd and officiating head geometry offline in Blender.

Inputs are local temporary head meshes. Only a compact game mesh per role
and the cooked material are required by the game.
"""
from pathlib import Path
import struct
import sys

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cast_geometry import orient, parts, unit
from fit_grooms import Reference, scalp

saved = Path(__file__).resolve().parents[1] / 'Saved'
seats = saved / 'StandCast'
players = saved / 'Players'
sources = [f'Seat{i:02}' for i in range(8)] + ['Home', 'Visitor', 'Tour02', 'Tour03',
                                               'Tour04', 'Tour05', 'Tour06', 'Tour08']
seats.mkdir(exist_ok=True)


def load(slot):
    mesh = parts(slot, seats if slot.startswith('Seat') else players)
    orient(mesh)
    return next(v for k, v in mesh.items() if k.startswith('head_'))


def smooth(low, high, x):
    t = np.clip((x-low)/(high-low), 0, 1)
    return t*t*(3-2*t)


def measure(slot):
    v, f = load(slot)
    # Retain the real profile and eyelids. Tuck the bottom of the
    # neck inside the shirt without stretching the jaw.
    x, y, z = v[:, :3].T.copy()
    side = smooth(5.8, 8.83, np.abs(y))
    jaw = smooth(3.65, 6.2, x)*(1-smooth(13.4, 16.04, -z))
    base = (1-jaw)*smooth(9.8-side, 14.7-side, -z)
    direction = unit(np.stack((x+1.7, y, np.zeros_like(z)), axis=1))
    v[:, 0] += (-2.+5.83*direction[:, 0]-x)*base
    v[:, 1] += (5.63*direction[:, 1]-y)*base
    v[:, 3:6] = unit(v[:, 3:6]*(1-base[:, None])+direction*base[:, None])
    keep = np.min(v[f, 2], axis=1) > -16.85
    return v, f[keep]


def reduce_head(v, faces, target):
    # Keep far more vertices on recognisable features than on the skull.
    # Retain the original normal and skin coordinates through decimation.
    used, i = np.unique(faces.flatten(), return_inverse=True)
    points, tris = v[used], i.reshape(-1, 3)[:, ::-1]
    mesh = bpy.data.meshes.new('Official')
    mesh.from_pydata(points[:, :3].tolist(), [], tris.tolist())
    mesh.update()
    for name, attr in [('skin', points[:, [9,10,11]]), ('smooth', points[:, 3:6])]:
        data = mesh.attributes.new(name=name, type='FLOAT_VECTOR', domain='POINT')
        data.data.foreach_set('vector', np.ascontiguousarray(attr, dtype='<f4').ravel())
    actor = bpy.data.objects.new('Crew', mesh)
    bpy.context.scene.collection.objects.link(actor)
    bpy.context.view_layer.objects.active = actor
    actor.select_set(True)
    mod = actor.modifiers.new(name='Portrait', type='DECIMATE')
    mod.ratio = min(1, target/len(tris))
    mod.use_collapse_triangulate = True
    try:
        graph = bpy.context.evaluated_depsgraph_get()
        output = actor.evaluated_get(graph).data
        output.calc_loop_triangles()
        rows = len(output.vertices)
        indices = np.empty(3*len(output.loop_triangles), dtype=np.int32)
        output.loop_triangles.foreach_get('vertices', indices)
        indices = indices.reshape(-1, 3)[:, ::-1]
        xyz = np.empty((rows, 3), dtype=np.float32)
        uv = np.empty_like(xyz)
        normal = np.empty_like(xyz)
        output.vertices.foreach_get('co', xyz.ravel())
        output.attributes['skin'].data.foreach_get('vector', uv.ravel())
        output.attributes['smooth'].data.foreach_get('vector', normal.ravel())
        return np.hstack((xyz, unit(normal), uv)), indices
    finally:
        bpy.data.objects.remove(actor, do_unlink=True)
        bpy.data.meshes.remove(mesh)


def lock_set(blob, count):
    _, n, knot_count = struct.unpack_from('<III', blob)
    rows = np.frombuffer(blob, '<i2', offset=12).reshape(n,knot_count+1,3)
    # 3 knots per guide plus an outward normal. Preserve the hairline
    # at low resolution by carrying a scalp weight on the skin too.
    return rows[:count, [0,1,1+(knot_count-1)//2,knot_count]].copy()


def style(salon, slot, v, faces):
    cut = ['Casual','CurlyFade','SlickBack','Messy','360Waves','Casual',
           'SweptUp','SlickBack','SweptUp','360Waves','Messy','SlickBack',
           'Coil','BrushCut','Casual','AfroFade'][sources.index(slot)]
    profile = sources.index(slot)
    length = .66 if slot=='Seat07' else .89
    strands, roots = salon.style(v, 'Hair_S_'+cut, 0, length, 36+profile)
    brow, _ = salon.style(v, 'Eyebrows_M_Natural', 1, .81, 36+profile)
    alpha = scalp(roots, faces).astype('f')/255.
    # The distant model cannot resolve individual hairs. Swell the
    # covered surface slightly and use the same hairline on that mesh.
    shell = np.column_stack((v,alpha))
    low = shell.copy()
    low[:,:3] += v[:,3:6]*(alpha*(.53+.8*smooth(2.,8.,v[:,2])))[:,None]
    return shell,low,lock_set(strands,2400),lock_set(brow,206)


def write_part(out, v, f):
    if not np.isfinite(v).all() or f.min()<0 or f.max()>=len(v):
        raise ValueError('Invalid venue head')
    if np.max(np.abs(v[:, :3]))>22 or v.shape[1]!=9 or f.shape[1]!=3:
        raise ValueError('Unexpected head layout')
    out.write(struct.pack('<ii', len(v), len(f)))
    out.write(v.astype('<f4').tobytes())
    out.write(f.astype('<i4').tobytes())


def export(salon, slot, destination):
    v, f = measure(slot)
    full, distant, hair, brows = style(salon,slot,v,f)
    # Eye and scalp shading are baked into the far silhouette. At
    # balcony distance a separate globe is much smaller than one pixel.
    balcony = reduce_head(distant, f, 308)
    lower = reduce_head(distant, f, 1120)
    upper = reduce_head(full, f, 6250)
    target = destination/(slot+'.head')
    temporary = target.with_suffix('.staging')
    with temporary.open('wb') as out:
        out.write(b'BP03')
        for part in (lower, upper, balcony):
            write_part(out, *part)
        for bundle in (hair,brows):
            out.write(struct.pack('<i',len(bundle)))
            out.write(bundle.astype('<i2').tobytes())
    temporary.replace(target)
    print(f'BP_CAST {slot} balcony {len(balcony[1])} lower {len(lower[1])} high {len(upper[1])} triangles', flush=True)


if __name__ == '__main__':
    names = sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    folder = seats
    if names[:1] == ['--output']:
        folder = Path(names[1])
        folder.mkdir(parents=True, exist_ok=True)
        names = names[2:]
    studio = Reference()
    for name in (names or sources):
        if name not in sources:
            raise ValueError('Unknown stand member')
        export(studio, name, folder)
