# SPDX-License-Identifier: GPL-3.0-only
"""Reads unpacked Mortal Kombat 11 packages (see unpack.cpp) and extracts their Scaleform movies by name.
packages.py list FILE...      : class, size, offset and name of every export
packages.py movies OUT FILE...: writes MOVIE_NAME.swf; game data, keep it in private/
Summary: 0x28 names, 0x34 exports, 0x40 imports, each u32 count and u64 offset. A name is u32 length and
text. An export has 76 bytes: +0 class, +4 outer, +8 name, +0xC number, +0x34 size, +0x38 offset."""
import pathlib, struct, sys, zlib

class Package:
    def __init__(self, path):
        d = self.data = pathlib.Path(path).read_bytes()
        names, at, exports, export_at, imports, import_at = struct.unpack_from('<IQIQIQ', d, 0x28)
        self.names = []
        for _ in range(names):
            size, = struct.unpack_from('<i', d, at)
            self.names.append(d[at + 4:at + 3 + size].decode('latin1')); at += 4 + size
        step = 20 if not imports else (export_at - import_at) // imports
        self.imports = [struct.unpack_from('<5i', d, import_at + step * i) for i in range(imports)]
        self.exports = []
        for i in range(exports):
            e = export_at + 76 * i
            kind, outer, name, number = struct.unpack_from('<4i', d, e)
            size, offset = struct.unpack_from('<IQ', d, e + 0x34)
            self.exports.append((kind, outer, self.names[name] + (f'_{number - 1}' if number else ''), size, offset))
    def object_name(self, index):
        if index > 0: return self.exports[index - 1][2]
        if index < 0: return self.import_name(self.imports[-index - 1])
        return 'None'
    def import_name(self, entry):
        return self.names[entry[1]] if 0 <= entry[1] < len(self.names) else '?'

def movie(data):
    for tag in (b'GFX', b'CFX', b'FWS', b'CWS'):
        at = data.find(tag)
        if at < 0 or not 5 <= data[at + 3] <= 20: continue
        size, = struct.unpack_from('<I', data, at + 4)
        body = data[at + 8:]
        if tag[:1] == b'C': body = zlib.decompressobj().decompress(body)
        return b'FWS' + data[at + 3:at + 8] + body[:size - 8]

if __name__ == '__main__':
    files = sys.argv[2:] if sys.argv[1] == 'list' else sys.argv[3:]
    out = pathlib.Path(sys.argv[2])
    if sys.argv[1] == 'movies': out.mkdir(parents=True, exist_ok=True)
    for f in files:
        p = Package(f)
        for kind, outer, name, size, offset in p.exports:
            if sys.argv[1] == 'list': print(pathlib.Path(f).stem, p.object_name(kind), size, hex(offset), p.object_name(outer) + '.' + name)
            elif (m := movie(p.data[offset:offset + min(size, 0x400)]) and movie(p.data[offset:offset + size])):
                (out / (name + '.swf')).write_bytes(m); print(pathlib.Path(f).stem, name, 'version', m[3], len(m))
