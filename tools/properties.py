# SPDX-License-Identifier: GPL-3.0-only
"""Reads the named properties of exports in unpacked Mortal Kombat 11 packages (see packages.py).
A property is name, type (each u32 index and u32 number), u32 size, u32 index, value; "None" ends the list.
Objects come back as export numbers (from 1) or, for other packages, as their name."""
import struct
from packages import Package

class Reader(Package):
    def name(self, at):
        i, n = struct.unpack_from('<ii', self.data, at)
        if not 0 <= i < len(self.names): raise ValueError(f'name {i}')
        return self.names[i] + (f'_{n - 1}' if n else '')
    def kind(self, i): return self.object_name(self.exports[i - 1][0])
    def link(self, i): return i if i > 0 else self.object_name(i) if i else None
    def path(self, i):
        out = []
        while i > 0: out.append(self.exports[i - 1][2]); i = self.exports[i - 1][1]
        return '.'.join(reversed(out))
    def props(self, i):
        """name -> value; a name that comes more than once (static arrays) keeps its first value here. {} if unreadable."""
        size, at = self.exports[i - 1][3:]
        try: found = self._list(at, at + size)[0]
        except (ValueError, struct.error, IndexError): return {}
        out = {}
        for n, _, v in found: out.setdefault(n, v)
        return out
    def _list(self, at, end):
        out = []
        while at < end:
            n = self.name(at); at += 8
            if n == 'None': return out, at
            t = self.name(at); size, index = struct.unpack_from('<ii', self.data, at + 8); at += 16
            if t == 'StructProperty': s = self.name(at); at += 8; v = self._struct(s, at, size)
            else: v = self._value(t, at, size); size = size or (4 if t == 'BoolProperty' else 0)
            if size < 0: raise ValueError('size')
            out.append((n, index, v)); at += size
        return out, at
    def _value(self, t, at, size):
        d = self.data
        if t in ('ByteProperty', 'EnumProperty'): return self.name(at) if size == 8 else d[at]
        if t == 'BoolProperty': return bool(d[at])
        if t == 'IntProperty': return struct.unpack_from('<i', d, at)[0]
        if t == 'FloatProperty': return struct.unpack_from('<f', d, at)[0]
        if t in ('ObjectProperty', 'ComponentProperty', 'ClassProperty', 'InterfaceProperty'): return self.link(struct.unpack_from('<i', d, at)[0])
        if t == 'NameProperty': return self.name(at)
        if t == 'StrProperty':
            n, = struct.unpack_from('<i', d, at)
            return d[at + 4:at + 3 + n].decode('latin1') if n >= 0 else d[at + 4:at + 2 - 2 * n].decode('utf-16le')
        if t == 'ArrayProperty': return self._array(at + 4, size - 4, struct.unpack_from('<i', d, at)[0])
        return d[at:at + size]
    def _struct(self, s, at, size):
        s = s.lstrip('F') if s[:1] == 'F' else s
        if size == 12 and s == 'Vector': return struct.unpack_from('<3f', self.data, at)
        if size == 12 and s == 'Rotator': return struct.unpack_from('<3i', self.data, at)
        if s == 'BoxSphereBounds' and size == 28: return struct.unpack_from('<7f', self.data, at)
        if s in ('Guid', 'Color', 'LinearColor', 'Matrix', 'Vector4', 'Quat', 'Plane'): return self.data[at:at + size]
        try:
            found, after = self._list(at, at + size)
            if after == at + size: return {n: v for n, _, v in reversed(found)}
        except (ValueError, struct.error, IndexError): pass
        return self.data[at:at + size]
    def _array(self, at, size, count):
        if not count: return []
        try:
            out, q = [], at
            for _ in range(count): v, q = self._list(q, at + size); out.append({n: x for n, _, x in reversed(v)})
            if q == at + size: return out
        except (ValueError, struct.error, IndexError): pass
        if size == 4 * count:
            v = struct.unpack_from(f'<{count}i', self.data, at)
            return [self.link(x) for x in v] if all(-len(self.imports) <= x <= len(self.exports) for x in v) else list(v)
        if size == 8 * count:
            try: return [self.name(at + 8 * i) for i in range(count)]
            except ValueError: pass
        return self.data[at:at + size]
