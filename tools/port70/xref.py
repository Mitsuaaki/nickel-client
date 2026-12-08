# Where a function of a build is referenced: call/jmp rel32 sites, RIP-relative lea, and 8-byte pointers in .rdata
# (vtable slots, with the slot's table start guessed and its RTTI class name when there is one).
# python tools/port70/xref.py <exe> 0xRVA [0xRVA...]
import sys, struct, bisect
import numpy as np
sys.path.insert(0, 'tools')
import port_build as pb

class Img:
    def __init__(self, path):
        self.i = pb.load(path); raw = self.i['raw']; self.raw = raw
        e = struct.unpack_from('<I', raw, 0x3c)[0]; self.base = struct.unpack_from('<Q', raw, e + 24 + 24)[0]
        va, vs, rs, rp = self.i['secs']['.text']; self.tva = va; self.text = np.frombuffer(raw[rp:rp + min(vs, rs)], dtype=np.uint8)
        va, vs, rs, rp = self.i['secs']['.rdata']; self.rva = va; n = min(vs, rs) // 8 * 8
        self.rdata = np.frombuffer(raw[rp:rp + n], dtype='<u8'); self.rsize = n
        self.starts = [f[0] for f in self.i['funcs']]; self._rel = None
    def func(self, a):
        k = bisect.bisect_right(self.starts, a) - 1
        return self.i['funcs'][k] if k >= 0 and self.i['funcs'][k][0] <= a < self.i['funcs'][k][1] else None
    def rel_targets(self):
        if self._rel is None:
            t = self.text.astype(np.int64); n = len(t) - 4
            d = t[:n] | (t[1:n + 1] << 8) | (t[2:n + 2] << 16) | (t[3:n + 3] << 24)
            d = np.where(d >= 2 ** 31, d - 2 ** 32, d)
            self._rel = np.arange(n, dtype=np.int64) + self.tva + 4 + d   # target if a rel32 field starts at each byte
        return self._rel
    def code_refs(self, target):
        out = []
        for p in np.nonzero(self.rel_targets() == target)[0]:
            p = int(p) + self.tva; b = self.i['rd'](p - 3, 3)
            kind = 'call' if b[2] == 0xe8 else 'jmp' if b[2] == 0xe9 else 'lea' if b[1] == 0x8d else 'jcc' if b[1] == 0x0f else 'rip'
            out.append((kind, p, self.func(p)))
        return out
    def ptr_refs(self, target):
        return [self.rva + int(k) * 8 for k in np.nonzero(self.rdata == self.base + target)[0]]
    def q(self, rva):
        b = self.i['rd'](rva, 8); return struct.unpack('<Q', b)[0] if len(b) == 8 else 0
    def is_code(self, va):
        r = va - self.base; return self.tva <= r < self.tva + len(self.text)
    def vtable(self, slot):
        # walk back while the previous qword is a code pointer; the qword before the table is the RTTI locator
        s = slot
        while self.is_code(self.q(s - 8)): s -= 8
        name = None; col = self.q(s - 8) - self.base
        if self.rva <= col < self.rva + self.rsize:
            td = struct.unpack('<I', self.i['rd'](col + 12, 4))[0]
            nm = self.i['rd'](td + 16, 120).split(b'\0')[0]
            if nm.startswith(b'.?A'): name = nm.decode(errors='replace')
        return s, (slot - s) // 8, name

if __name__ == '__main__':
    im = Img(sys.argv[1])
    for a in sys.argv[2:]:
        t = int(a, 16); print('==', hex(t))
        for kind, p, f in im.code_refs(t): print(' ', kind, hex(p), 'in', hex(f[0]) + f'+{p - f[0]:#x}' if f else None)
        for s in im.ptr_refs(t):
            vt, idx, name = im.vtable(s); print('  ptr', hex(s), 'table', hex(vt), 'slot', idx, f'(+{idx * 8:#x})', name)
