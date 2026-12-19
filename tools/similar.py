# SPDX-License-Identifier: GPL-3.0-only
"""similar.py FROM.exe TO.exe CACHE RVA... : functions of the other program that look alike, by their instruction names.
For programs with a common ancestor (Injustice 2 and Mortal Kombat 11), where bytes differ. Prints the five best with a score."""
import sys, struct, pickle, os, collections, math
import capstone
def functions(path, cache):
    if os.path.exists(cache): return pickle.load(open(cache, 'rb'))
    d = open(path, 'rb').read(); pe, = struct.unpack_from('<I', d, 0x3C)
    n, = struct.unpack_from('<H', d, pe + 6); opt, = struct.unpack_from('<H', d, pe + 20); s = {}
    for i in range(n):
        o = pe + 24 + opt + 40 * i; s[d[o:o + 8].rstrip(b'\0')] = struct.unpack_from('<4I', d, o + 8)
    _, v, size, raw = s[b'.text']; t = d[raw:raw + size]; _, _, psize, praw = s[b'.pdata']
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64); out = {}
    for i in range(psize // 12):
        a, b, u = struct.unpack_from('<3I', d, praw + 12 * i)
        if not v <= a < b <= v + size or b - a > 20000: continue
        ops = [m if m != 'lea' else 'lea' for _, _, m, _ in md.disasm_lite(t[a - v:b - v], a)]
        out[a] = (len(ops), collections.Counter(zip(ops, ops[1:], ops[2:])))
    pickle.dump(out, open(cache, 'wb')); return out
def main():
    a = functions(sys.argv[1], sys.argv[3] + '.a'); b = functions(sys.argv[2], sys.argv[3] + '.b')
    df = collections.Counter(g for _, c in b.values() for g in c); N = len(b)
    w = lambda g: math.log(N / (1 + df[g]))
    for arg in sys.argv[4:]:
        rva = int(arg, 16)
        if rva not in a: print(arg, "no function table entry"); continue
        n, c = a[rva]; best = []
        for r, (m, e) in b.items():
            if not n * .5 <= m <= n * 2: continue
            both = sum(min(k, e[g]) * w(g) for g, k in c.items() if g in e)
            if both <= 0: continue
            total = sum(max(k, e.get(g, 0)) * w(g) for g, k in c.items()) + sum(k * w(g) for g, k in e.items() if g not in c)
            best.append((both / total, r, m))
        best.sort(reverse=True); print(arg, n, ' '.join(f'{r:x}:{s:.2f}' for s, r, m in best[:5]), flush=True)
main()
