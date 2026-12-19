# SPDX-License-Identifier: GPL-3.0-only
"""Reads Havok 2018 tag files ("TAG0"), which describe their own types, and turns their shapes into triangles.
load(bytes) returns the first object as dicts, lists and numbers; triangles(shape) yields triples of points.
Units are metres. Written from the files themselves; used for the Krypt's collision shapes (docs/krypt-map.md)."""
import math, struct

class Type:
    __slots__ = ('name', 'args', 'parent', 'format', 'sub', 'size', 'align', 'fields')
    def __init__(self): self.name = ''; self.args = {}; self.parent = self.sub = None; self.format = self.size = self.align = 0; self.fields = []

def sections(d, at, end):
    while at + 8 <= end:
        head, = struct.unpack_from('>I', d, at)
        size = head & 0x3FFFFFFF
        if size < 8: return
        yield d[at + 4:at + 8], at + 8, at + size
        at += size

class Packed:
    """Numbers of 1 to 9 bytes; the leading bits give the length."""
    def __init__(self, d, at, end): self.d, self.at, self.end = d, at, end
    def __call__(self):
        d, at = self.d, self.at; b = d[at]
        if b < 0x80: n, v = 1, b
        elif b < 0xC0: n, v = 2, b & 0x3F
        elif b < 0xE0: n, v = 3, b & 0x1F
        elif b < 0xE8: n, v = 4, b & 7
        elif b < 0xF0: n, v = 5, b & 7
        elif b < 0xF8: n, v = 8, b & 7
        elif b == 0xF8: n, v = 6, 0
        else: n, v = 9, 0
        for i in range(1, n): v = v << 8 | d[at + i]
        self.at += n
        return v

class File:
    def __init__(self, d):
        self.d = d; part = {}
        def walk(at, end):
            for tag, a, b in sections(d, at, end):
                part[tag] = (a, b)
                if tag in (b'TAG0', b'TYPE', b'INDX'): walk(a, b)
        walk(0, len(d)); self.part = part
        text = lambda tag: [s.decode('latin1') for s in d[slice(*part[tag])].split(b'\0')] if tag in part else []
        names, fields = text(b'TSTR') or text(b'TST1'), text(b'FSTR') or text(b'FST1')
        tag = b'TNA1' if b'TNA1' in part else b'TNAM'
        r = Packed(d, *part[tag]); self.types = [None] + [Type() for _ in range(r() - 1)]
        for t in self.types[1:]:
            t.name = names[r()]
            for _ in range(r()): key = names[r()]; t.args[key] = r()
        tag = b'TBDY' if b'TBDY' in part else b'TBOD'
        r = Packed(d, *part[tag])
        while r.at < r.end:
            i = r()
            if not i: continue
            t = self.types[i]; t.parent = self.types[r()]; flags = r()
            if flags & 1: t.format = r()
            if flags & 2: t.sub = self.types[r()]
            if flags & 4: r()
            if flags & 8: t.size = r(); t.align = r()
            if flags & 0x10: r()
            if flags & 0x20:
                for _ in range(r() & 0xFFFF): name = fields[r()]; fl = r(); offset = r(); t.fields.append((name, fl, offset, self.types[r()]))
            if flags & 0x40:
                for _ in range(r()): r(); r()
            if flags & 0x80: r()
        a, b = part[b'ITEM']; self.items = [struct.unpack_from('<3I', d, i) for i in range(a, b, 12)]
        self.base = part[b'DATA'][0]; self.known = {}
    def kind(self, t):
        while t and not t.format: t = t.parent
        return t
    def item(self, i):
        if not i: return None
        if i in self.known: return self.known[i]
        head, at, count = self.items[i]; t = self.types[head & 0xFFFFFF]; at += self.base
        if not head >> 28 & 2:  # one object
            out = self.known[i] = {}
            value = self.value(t, at)
            if not isinstance(value, dict): self.known[i] = value; return value
            out.update(value); out['_type'] = t.name
            return out
        k = self.kind(t); f = k.format & 0x1F if k else 0; raw = None
        if f == 4 and not t.fields:
            code = {1: 'B', 2: 'H', 4: 'I', 8: 'Q'}[t.size or k.size]
            raw = list(struct.unpack_from(f'<{count}{code}', self.d, at))
        if f == 3: self.known[i] = self.d[at:at + count].split(b'\0')[0].decode('latin1'); return self.known[i]
        out = self.known[i] = raw if raw is not None else [self.value(t, at + j * self.size(t)) for j in range(count)]
        return out
    def size(self, t):
        while t:
            if t.size: return t.size
            t = t.parent
        return 0
    def value(self, t, at):
        k = self.kind(t)
        if not k: return None
        f = k.format & 0x1F; d = self.d
        if f == 7:
            out = {}; chain = []; c = t
            while c: chain.append(c); c = c.parent
            for c in reversed(chain):
                for name, _, offset, kind in c.fields: out[name] = self.value(kind, at + offset)
            return out
        if f == 4:
            code = {1: 'b', 2: 'h', 4: 'i', 8: 'q'}[self.size(t)]
            return struct.unpack_from('<' + (code if k.format & 0x200 else code.upper()), d, at)[0]
        if f == 5:
            if self.size(t) == 4: return struct.unpack_from('<f', d, at)[0]
            if self.size(t) == 2: return struct.unpack('<f', b'\0\0' + d[at:at + 2])[0]
            return d[at]
        if f == 2: return any(d[at:at + self.size(t)])
        if f in (3, 6): return self.item(struct.unpack_from('<Q', d, at)[0] & 0xFFFFFFFF)
        if f == 8:
            if k.format & 0x20:  # fixed length: vectors, matrices
                n = k.format >> 8; step = self.size(k.sub)
                return [self.value(k.sub, at + j * step) for j in range(n)]
            return self.item(struct.unpack_from('<Q', d, at)[0] & 0xFFFFFFFF) or []
        return None

def load(d): return File(d).item(1)

def _faces(shape, points):
    for face in shape['faces']:
        ring = shape['indices'][face['firstIndex']:face['firstIndex'] + face['numIndices']]
        for i in range(1, len(ring) - 1): yield points[ring[0]], points[ring[i]], points[ring[i + 1]]

def _mesh(shape):
    """Compressed mesh. Each section packs its own vertices into 11, 11 and 10 bits; vertices shared between
    sections have 21, 21 and 22 bits over the whole mesh. A primitive is a quad, or a triangle if c equals d."""
    tree = shape['data']['meshTree']; low, high = tree['domain']['min'], tree['domain']['max']
    step = [(high[i] - low[i]) / ((1 << (22 if i == 2 else 21)) - 1) for i in range(3)]
    shared = [(low[0] + (v & 0x1FFFFF) * step[0], low[1] + (v >> 21 & 0x1FFFFF) * step[1], low[2] + (v >> 42) * step[2]) for v in tree['sharedVertices']]
    for s in tree['sections']:
        c = s['codecParms']; n = s['numPackedVertices']; first = s['firstPackedVertexIndex']
        own = [(c[0] + (v & 0x7FF) * c[3], c[1] + (v >> 11 & 0x7FF) * c[4], c[2] + (v >> 22) * c[5]) for v in tree['packedVertices'][first:first + n]]
        point = lambda i: own[i] if i < n else shared[tree['sharedVerticesIndex'][s['firstSharedVertexIndex'] + i - n]]
        for k in range(s['firstPrimitiveIndex'], s['firstPrimitiveIndex'] + s['numPrimitives']):
            a, b, c2, d = tree['primitives'][k]['indices']
            if (a, b, c2, d) == (0xDE, 0xAD, 0xDE, 0xAD): continue
            yield point(a), point(b), point(c2)
            if c2 != d: yield point(a), point(c2), point(d)

def _sphere(centre, radius, rings=6, sides=12):
    p = lambda i, j: (centre[0] + radius * math.sin(math.pi * i / rings) * math.cos(2 * math.pi * j / sides), centre[1] + radius * math.sin(math.pi * i / rings) * math.sin(2 * math.pi * j / sides), centre[2] + radius * math.cos(math.pi * i / rings))
    for i in range(rings):
        for j in range(sides):
            if i: yield p(i, j), p(i + 1, j), p(i, j + 1)
            if i < rings - 1: yield p(i + 1, j), p(i + 1, j + 1), p(i, j + 1)

def triangles(shape):
    kind = shape['_type']
    if kind == 'hknpCompressedMeshShape':
        if shape['externShapes'] or shape['numConvexShapes']: raise ValueError('mesh with other shapes inside')
        yield from _mesh(shape)
    elif kind == 'hknpSphereShape': yield from _sphere(shape['vertices'][0], shape['convexRadius'])
    elif kind == 'hknpCompoundShape':
        for e in shape['instances']['elements']:
            if e['isEmpty']: continue
            t, s = e['transform'], e['scale']
            put = lambda p: tuple(t[i] * p[0] * s[0] + t[4 + i] * p[1] * s[1] + t[8 + i] * p[2] * s[2] + t[12 + i] for i in range(3))
            for tri in triangles(e['shape']): yield tuple(put(p) for p in tri)
    elif 'faces' in shape: yield from _faces(shape, [tuple(v[:3]) for v in shape['vertices']])  # box, cylinder, convex
    else: raise ValueError(kind)
