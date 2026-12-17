"""Local MetaHuman head sections in metres of the original model, aligned to centimetres around the eyes."""
from pathlib import Path
import struct
import numpy as np

players = Path(__file__).resolve().parents[1] / "Saved" / "Players"

def parts(slot, folder=players):
    result = {}
    with (folder / (slot + '.bin')).open('rb') as data:
        revision, count = struct.unpack('<ii', data.read(8))
        if revision != 1:
            raise ValueError('Unknown player version')
        for _ in range(count):
            size, = struct.unpack('<i', data.read(4))
            name = data.read(abs(size) * (2 if size < 0 else 1)).decode('ascii' if size > 0 else 'utf-16le').rstrip('\0')
            n, m = struct.unpack('<ii', data.read(8))
            v = np.frombuffer(data.read(44*n), '<f4').reshape(-1, 11).copy()
            f = np.frombuffer(data.read(12*m), '<i4').reshape(-1, 3)
            if name.startswith(('head_', 'eyeLeft_', 'eyeRight_', 'teeth_')):
                result[name] = v, f
    if len(result) != 4:
        raise ValueError('Expected face, teeth and two eyes in ' + slot)
    return result


def unit(n):
    return n / np.maximum(1.e-8, np.linalg.norm(n, axis=-1, keepdims=True))


def center(vertices):
    return (vertices.max(axis=0) + vertices.min(axis=0)) * .5


def eye_frame(mesh):
    a, b = (center(v[:, :3]) for name, (v, _) in mesh.items() if name.startswith('eye'))
    mid = (a+b)*.5
    right = a-b
    right[2] = 0
    right = unit(right)
    up = np.array((0, 0, 1), dtype='f')
    front = np.cross(right, up)
    head = next(v for name, (v, _) in mesh.items() if name.startswith('head_'))
    if np.dot(front, mid-center(head[:, :3])) < 0:
        front *= -1
    axes = np.stack((front, np.cross(up, front), up), axis=1)
    return mid, axes, 6.28 / np.linalg.norm(a-b)


def orient(mesh):
    mid, axes, scale = eye_frame(mesh)
    for vertices, _ in mesh.values():
        vertices[:, :3] = ((vertices[:, :3] - mid) @ axes)*scale + (8.25, 0, .48)
        for i in (3, 6):
            vertices[:, i:i+3] = vertices[:, i:i+3] @ axes
