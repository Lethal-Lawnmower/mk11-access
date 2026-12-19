# SPDX-License-Identifier: GPL-3.0-only
"""match.py FROM.exe TO.exe RVA... : finds the same functions in the other program.
Takes the code at RVA with every rip-relative, call and jump operand masked and searches .text of the other file;
the pattern grows until one place is left."""
import sys, struct, re
import capstone
def text(path):
    d = open(path, 'rb').read(); pe, = struct.unpack_from('<I', d, 0x3C)
    n, = struct.unpack_from('<H', d, pe + 6); opt, = struct.unpack_from('<H', d, pe + 20)
    for i in range(n):
        o = pe + 24 + opt + 40 * i
        if d[o:o + 5] == b'.text':
            size, rva, raw_size, raw = struct.unpack_from('<4I', d, o + 8); return d[raw:raw + raw_size], rva
def main():
    a, abase = text(sys.argv[1]); b, bbase = text(sys.argv[2])
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64); md.detail = True
    for arg in sys.argv[3:]:
        rva = int(arg, 16); at = rva - abase; pattern = b''; hits = []
        for ins in md.disasm(a[at:at + 1200], rva):
            raw = bytes(ins.bytes); mask = [False] * len(raw)
            rel = ins.group(capstone.x86.X86_GRP_CALL) or ins.group(capstone.x86.X86_GRP_JUMP)
            if rel and ins.imm_size == 4: mask[ins.imm_offset:ins.imm_offset + 4] = [True] * 4
            for op in ins.operands:
                if op.type == capstone.x86.X86_OP_MEM and op.mem.base == capstone.x86.X86_REG_RIP:
                    mask[ins.disp_offset:ins.disp_offset + 4] = [True] * 4
            pattern += b''.join(b'[\x00-\xff]' if m else re.escape(bytes([c])) for c, m in zip(raw, mask))
            if ins.address - rva < 24: continue
            hits = [m.start() + bbase for m in re.finditer(pattern, b, re.S)][:4]
            if len(hits) < 2: break
            if ins.id in (capstone.x86.X86_INS_INT3,): break
        print(arg, ' '.join(f'{h:x}' for h in hits) or 'none', flush=True)
main()
