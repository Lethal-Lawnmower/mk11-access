# SPDX-License-Identifier: GPL-3.0-only
"""Static lookups in the game program (x64): functions from .pdata, classes from RTTI, references, disassembly.
binary.py EXE CACHE classes PATTERN | vtable CLASS | xref ADDRESS... | string TEXT... | dis ADDRESS [BYTES] | calls ADDRESS"""
import bisect, pathlib, pickle, re, struct, sys
import capstone
BASE = 0x140000000

class Binary:
    def __init__(self, exe, cache):
        d = pathlib.Path(exe).read_bytes(); pe, = struct.unpack_from('<I', d, 0x3C)
        count, opt = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
        self.sections = {}
        size = struct.unpack_from('<I', d, pe + 24 + 56)[0]; self.image = bytearray(size)
        for i in range(count):
            s = pe + 24 + opt + 40 * i; name = d[s:s + 8].rstrip(b'\0').decode()
            vs, va, rs, ro = struct.unpack_from('<4I', d, s + 8)
            self.image[va:va + min(vs, rs)] = d[ro:ro + min(vs, rs)]
            self.sections.setdefault(name, (va, vs))
        self.image = bytes(self.image)
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        va, vs = self.sections['.pdata']
        self.unwind = {}
        for o in range(va, va + vs - 11, 12):
            b, e, u = struct.unpack_from('<3I', self.image, o)
            if b: self.unwind[b] = (e, u)
        self.starts = sorted(self.unwind)
        cache = pathlib.Path(cache)
        if cache.exists(): self.refs, self.vtables = pickle.loads(cache.read_bytes())
        else:
            self._scan(); cache.write_bytes(pickle.dumps((self.refs, self.vtables)))
    def u32(self, rva): return struct.unpack_from('<I', self.image, rva)[0]
    def u64(self, rva): return struct.unpack_from('<Q', self.image, rva)[0]
    def function(self, rva):
        """Start of the function holding rva, following chained unwind records."""
        i = bisect.bisect_right(self.starts, rva) - 1
        if i < 0: return None
        start = self.starts[i]
        if rva >= self.unwind[start][0]: return None
        while True:
            u = self.unwind[start][1]
            if not (self.image[u] >> 3) & 4: return start
            n = (self.image[u + 2] + 1) & ~1; parent = self.u32(u + 4 + 2 * n)
            if parent == start or parent not in self.unwind: return start
            start = parent
    def end(self, rva):
        """End of a function; its chained pieces usually follow it directly."""
        i = bisect.bisect_left(self.starts, rva); stop = self.unwind.get(rva, (rva + 0x100, 0))[0]
        while i + 1 < len(self.starts) and self.starts[i + 1] == stop and self.function(stop) == rva:
            i += 1; stop = self.unwind[self.starts[i]][0]
        return stop
    def _scan(self):
        """References: every RIP-relative lea/mov/call/jmp, plus absolute pointers in data."""
        text, size = self.sections['.text']; img = self.image; total = len(img); refs = {}
        import numpy as np
        a = np.frombuffer(img, np.uint8)
        for pre, want in ((1, 'e8'), (1, 'e9')):
            at = np.nonzero(a[text:text + size - 5] == int(want, 16))[0] + text
            rel = np.frombuffer(b''.join(img[p + 1:p + 5] for p in at.tolist()), '<i4')
            t = at + 5 + rel
            for s, q in zip(at[(t >= text) & (t < text + size)].tolist(), t[(t >= text) & (t < text + size)].tolist()):
                if q in self.unwind or want == 'e8' and q % 16 == 0: refs.setdefault(q, []).append(s)
        ops = {0x8D, 0x8B, 0x89, 0x3B, 0x39, 0x0F, 0xFF, 0x83, 0xC7, 0x80, 0x38, 0x8A, 0x88, 0xC6, 0x10, 0x11}
        m = np.nonzero((a[text + 1:text + size - 5] & 0xC7) == 5)[0] + text + 1
        for p in m.tolist():
            if img[p - 1] not in ops: continue
            t = p + 5 + struct.unpack_from('<i', img, p + 1)[0]
            if 0x1000 <= t < total: refs.setdefault(t, []).append(p - 1)
        for name in ('.rdata', '.data'):
            va, vs = self.sections[name]; q = np.frombuffer(img[va:va + vs // 8 * 8], '<u8')
            for i in np.nonzero((q > BASE + 0x1000) & (q < BASE + total))[0].tolist():
                refs.setdefault(int(q[i]) - BASE, []).append(va + 8 * i)
        self.refs = refs; self.vtables = {}
        va, vs = self.sections['.data']; types = {}
        for x in re.finditer(rb'\.\?A[VU][^\0]+', img[va:va + vs]): types[va + x.start() - 16] = x.group().decode('latin1')
        va, vs = self.sections['.rdata']
        for o in range(va, va + vs - 24, 4):
            if self.u32(o) == 1 and self.u32(o + 12) in types and self.u32(o + 20) == o:
                for r in refs.get(o, []): self.vtables.setdefault(types[self.u32(o + 12)], []).append((self.u32(o + 4), r + 8))
    def dis(self, rva, size=None):
        if size is None: size = self.end(rva) - rva
        return self.md.disasm(self.image[rva:rva + size], BASE + rva)
    def text(self, rva):
        e = self.image.find(b'\0', rva, rva + 200); s = self.image[rva:e] if e > rva else b''
        if len(s) > 2 and all(32 <= c < 127 for c in s): return s.decode()
        w = self.image[rva:rva + 120].split(b'\0\0')[0]
        s = w[::2]
        return 'L' + s.decode('latin1') if len(s) > 2 and not any(w[1::2]) and all(32 <= c < 127 for c in s) else None
    def note(self, ins):
        m = re.search(r'\[rip ([+-]) (0x[0-9a-f]+)\]', ins.op_str)
        t = ins.address + ins.size + int(m[1] + m[2], 16) - BASE if m else None
        if t is None and ins.mnemonic in ('call', 'jmp') and ins.op_str.startswith('0x'): return ''
        if t is None: return ''
        s = self.text(t); v = next((n for n, l in self.vtables.items() if any(x[1] == t for x in l)), None)
        return f'; {t:#x} ' + (repr(s) if s else '') + (v or '')

if __name__ == '__main__':
    b = Binary(sys.argv[1], sys.argv[2]); command, args = sys.argv[3], sys.argv[4:]
    if command == 'classes':
        for n in sorted(b.vtables):
            if re.search(args[0], n): print(n, [f'{o:#x}:{v:#x}' for o, v in b.vtables[n]])
    elif command == 'vtable':
        for o, v in b.vtables[args[0]]:
            n = 0
            while b.function(b.u64(v + 8 * n) - BASE if b.u64(v + 8 * n) > BASE else 0) or (n < 200 and 0x1000 <= b.u64(v + 8 * n) - BASE < 0x30B7000):
                print(f'{o:#x} +{8 * n:#x} {b.u64(v + 8 * n) - BASE:#x}'); n += 1
                if v + 8 * n in {x[1] - 8 for l in b.vtables.values() for x in l}: break
    elif command in ('xref', 'string'):
        for a in args:
            hits = [int(a, 16)] if command == 'xref' else [m.start() + 1 for m in re.finditer(b'\0' + re.escape(a.encode()) + b'\0', b.image)]
            for h in hits:
                r = b.refs.get(h, []); print(a, hex(h), len(r), ' '.join(f'{x:#x}(in {b.function(x) or 0:#x})' for x in r[:40]))
    elif command == 'dis':
        for i in b.dis(int(args[0], 16), int(args[1], 16) if len(args) > 1 else None): print(f'{i.address - BASE:x} {i.mnemonic} {i.op_str} {b.note(i)}')
