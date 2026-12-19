# SPDX-License-Identifier: GPL-3.0-only
"""Puts the Krypt's collision shapes where the level has them.
krypt_scene.py OUT.npz PACKAGE...: every solid body of the unpacked level packages, as world triangles (1 unit = 1 cm).
The output is game data: keep it in private/. Needs numpy.
There are two sources:
1. Actors of their own (doors, chests, lifts, some walls): a RigidBodyComponent that is not switched off, a mesh that
   names a shape (RigidBodySetup), and bIgnoreRigidBodyAsset not set. Place: shape, the component's offset, the actor.
2. Everything merged when the level was built (most walls and floors; those actors have bIgnoreRigidBodyAsset): the map
   CombineStaticRigidbodyInfo in the data of each Level. Key = what it belongs to and collides with, as bits; value =
   a list of shape, scale and matrix. The matrix is stored with the w column first.
Give all packages of the level together: one can use shapes of another."""
import math, struct, sys
import numpy as np
import havok_tag
from properties import Reader

TURN = 2 * math.pi / 65536
# Columns of `flags`: what the body belongs to and what it stops. Only these matter to a walking player.
FLAGS = ('bBelongsToLandscape', 'bBelongsToCharacter', 'bBelongsToGameplayObjects', 'bBelongsToGameplayBounds', 'bCollidesWithCharacter', 'bCollidesWithLandscape', 'bCollidesWithGameplayObjects', 'bCollidesWithDefault')

def rotation(r):
    """Rows are the rotated axes, as in the engine: a point p becomes p @ rotation."""
    p, y, l = (v * TURN for v in r)
    cp, sp, cy, sy, cr, sr = math.cos(p), math.sin(p), math.cos(y), math.sin(y), math.cos(l), math.sin(l)
    return np.array([[cp * cy, cp * sy, sp], [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp], [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp]])

def scale(p): return np.array(p.get('DrawScale3D') or (1, 1, 1), float) * p.get('DrawScale', 1.0)

def put(points, actor, part):
    """Local points of a part of an actor in the world."""
    q = points * (np.array(part.get('Scale3D') or (1, 1, 1), float) * part.get('Scale', 1.0)) @ rotation(part.get('Rotation') or (0, 0, 0)) + np.array(part.get('Translation') or (0, 0, 0), float)
    return (q - np.array(actor.get('PrePivot') or (0, 0, 0), float)) * scale(actor) @ rotation(actor.get('Rotation') or (0, 0, 0)) + np.array(actor.get('Location') or (0, 0, 0), float)

def shape_triangles(p, shape):
    _, _, _, size, at = p.exports[shape - 1]; d = p.data[at:at + size]
    found = list(havok_tag.triangles(havok_tag.load(d[d.find(b'TAG0') - 4:])['bodyCinfos'][0]['shape']))
    return np.array(found, float) * 100

def merged(p):
    """Yields (level number, key, entry) of the merged bodies. Entry: RigidBodyAsset, Scale, Transform."""
    if 'CombineStaticRigidbodyInfo' not in p.names: return
    head = struct.pack('<iiii', p.names.index('CombineStaticRigidbodyInfo'), 0, p.names.index('MapProperty'), 0)
    for i in range(1, len(p.exports) + 1):
        if p.kind(i) != 'Level': continue
        size, at = p.exports[i - 1][3:]; found = p.data.find(head, at, at + size)
        if found < 0: continue
        length, _, count = struct.unpack_from('<iii', p.data, found + 16); q = found + 28; end = found + 24 + length
        for _ in range(count):
            key, = struct.unpack_from('<I', p.data, q); fields, q = p._list(q + 4, end)
            for entry in dict((n, v) for n, _, v in fields)['RigidbodyInfo']: yield i, key, entry
        if q != end: raise ValueError(f'merged bodies of {p.path(i)}: {end - q} bytes left')

def put_merged(points, entry):
    m = np.frombuffer(entry['Transform'], '<f4').reshape(4, 4).astype(float)
    return points * np.array(entry['Scale']) @ m[:3, 1:] + m[3, 1:]

class World:
    """Several packages of one level. An object of another package is found by its name."""
    def __init__(self, files):
        self.packages = [Reader(f) for f in files]; self.homes = {}; self.shapes = {}
        for p in self.packages:
            for i in range(1, len(p.exports) + 1):
                if p.kind(i) in ('RigidBodyAsset', 'StaticMesh'): self.homes.setdefault((p.kind(i), p.exports[i - 1][2]), (p, i))
    def find(self, p, link, kind): return (p, link) if isinstance(link, int) else self.homes.get((kind, link))
    def shape(self, home):
        if home not in self.shapes: self.shapes[home] = shape_triangles(*home)
        return self.shapes[home]
    def bodies(self, p, missing):
        """Yields (actor number, properties, shape name, world triangles n x 3 x 3, flags) of bodies of their own."""
        for i in range(1, len(p.exports) + 1):
            if not p.kind(i).endswith('Actor'): continue
            actor = p.props(i)
            if actor.get('bIgnoreRigidBodyAsset'): continue
            parts = [c for c in actor.get('Components') or [] if isinstance(c, int)]
            rigid = [p.props(c) for c in parts if p.kind(c) == 'RigidBodyComponent']
            mesh = [p.props(c).get('StaticMesh') for c in parts if p.kind(c) == 'StaticMeshComponent']
            if not rigid or rigid[0].get('DisablePhysicsAsset') or not mesh or not mesh[0]: continue
            at, link = p, actor.get('RigidBodyOverride')
            if not link:
                home = self.find(p, mesh[0], 'StaticMesh')
                if not home: missing[mesh[0]] = missing.get(mesh[0], 0) + 1; continue
                at = home[0]; link = at.props(home[1]).get('RigidBodySetup')
            if not link: continue   # a body component without a shape stops nothing
            home = self.find(at, link, 'RigidBodyAsset')
            if not home: missing[link] = missing.get(link, 0) + 1; continue
            chosen = (rigid[0].get('CollisionFlagCollection') or [None])[0]
            if chosen is None: chosen = home[0].props(home[1]).get('CollisionFlags') or {}
            flags = [bool(chosen.get(f, f == 'bCollidesWithDefault')) for f in FLAGS]
            yield i, actor, home[0].exports[home[1] - 1][2], put(self.shape(home).reshape(-1, 3), actor, rigid[0]).reshape(-1, 3, 3), flags

if __name__ == '__main__':
    world = World(sys.argv[2:]); missing = {}; tris, owner, names, kinds, flags, meshes = [], [], [], [], [], []
    def add(t, name, kind, f, mesh):
        owner.append(np.full(len(t), len(names))); tris.append(t); names.append(name); kinds.append(kind); flags.append(f); meshes.append(mesh)
    for p in world.packages:
        for i, actor, shape, t, f in world.bodies(p, missing): add(t, p.path(i).split('.', 1)[1], p.kind(i), f, shape)
        for i, key, entry in merged(p):
            home = world.find(p, entry['RigidBodyAsset'], 'RigidBodyAsset')
            if not home: missing[entry['RigidBodyAsset']] = missing.get(entry['RigidBodyAsset'], 0) + 1; continue
            # Keys that occur: 100020 and 20020. Both are taken as solid for the player (inferred, see docs/krypt-map.md).
            add(put_merged(world.shape(home).reshape(-1, 3), entry).reshape(-1, 3, 3), p.path(i).split('.', 1)[1], f'merged {key:X}', [False] * 4 + [True] + [False] * 3, home[0].exports[home[1] - 1][2])
    tris = np.concatenate(tris)
    np.savez_compressed(sys.argv[1], triangles=tris.astype('f4'), owner=np.concatenate(owner).astype('i4'), names=names, kinds=kinds, flags=flags, shapes=meshes)
    print(len(names), 'bodies,', len(tris), 'triangles, from', tris.min((0, 1)).round(), 'to', tris.max((0, 1)).round(), 'shapes or meshes not found:', missing)
