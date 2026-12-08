# Compare a reference vtable with the new build's: python tools/port70/vtab.py 0xREF_VTABLE 0xNEW_VTABLE [first] [last]
# Each reference slot's function is matched (lib.match) and looked up in the new table: shows where slots moved.
import sys, struct
sys.path.insert(0, 'tools/port70')
import lib
ref, new = lib.imgs()
def q(img, rva): return struct.unpack('<Q', img['rd'](rva, 8))[0]
RB = struct.unpack_from('<Q', ref['raw'], struct.unpack_from('<I', ref['raw'], 0x3c)[0] + 48)[0]
NB = struct.unpack_from('<Q', new['raw'], struct.unpack_from('<I', new['raw'], 0x3c)[0] + 48)[0]
def table(img, base, vt, n):
    lo, sz = img['secs']['.text'][0], img['secs']['.text'][1]; out = []
    for i in range(n):
        v = q(img, vt + 8 * i) - base
        if not lo <= v < lo + sz: break
        out.append(v)
    return out
def text(which, a, n=4):
    return '; '.join(f'{x[2]} {x[3]}' for x in list(lib.pb.MD.disasm_lite(lib._s[which]['rd'](a, 48), a))[:n])
if __name__ == '__main__':
    rv, nv = int(sys.argv[1], 16), int(sys.argv[2], 16)
    a = table(ref, RB, rv, 2000); b = table(new, NB, nv, 2000); pos = {}
    for i, f in enumerate(b): pos.setdefault(f, i)
    print('slots', len(a), len(b))
    lo = int(sys.argv[3], 0) if len(sys.argv) > 3 else 0; hi = int(sys.argv[4], 0) if len(sys.argv) > 4 else len(a)
    for i in range(lo, min(hi, len(a))):
        m = lib.match(a[i]) if lib.func_of('ref', a[i]) else None
        j = pos.get(m[0]) if m else None
        print(f'{i:4d} +{i*8:#05x} {a[i]:#x} -> {("slot %d +%#x" % (j, j*8)) if j is not None else "?"} {m[1:] if m else ""} | {text("ref", a[i], 3)}' + ('' if j is not None else f' || new[{i}] {text("new", b[i], 3) if i < len(b) else ""}'))
    lib.save()

def side(rv, nv, lo, hi, shift=0):
    a = table(ref, RB, rv, 2000); b = table(new, NB, nv, 2000)
    for i in range(lo, hi):
        print(f'{i:4d} +{i*8:#05x} {text("ref", a[i], 2):<70} | {i+shift:4d} +{(i+shift)*8:#05x} {text("new", b[i+shift], 2) if i+shift < len(b) else ""}')

def align(rv, nv, depth=10):
    """Slot map {ref slot: new slot} of two vtables (functions compared by their first instructions, numbers masked)
    and the field votes {old displacement: Counter(new displacement)} read from the aligned pairs."""
    import difflib, collections
    a = table(ref, RB, rv, 4000); b = table(new, NB, nv, 4000)
    def head(which, f):
        out = []
        for x in lib.pb.MD.disasm_lite(lib._s[which]['rd'](f, 96), f):
            out.append((x[2], x[3]))
            if x[2] in ('ret', 'jmp', 'int3') or len(out) >= depth: break
        return out
    ha = [head('ref', f) for f in a]; hb = [head('new', f) for f in b]
    key = lambda h: '; '.join(lib.norm(m, o) for m, o in h)
    sm = difflib.SequenceMatcher(None, [key(h) for h in ha], [key(h) for h in hb], autojunk=False)
    slots = {}; fields = collections.defaultdict(collections.Counter)
    for tag, a0, a1, b0, b1 in sm.get_opcodes():
        if tag == 'equal' or (tag == 'replace' and a1 - a0 == b1 - b0):
            for k in range(a1 - a0):
                slots[a0 + k] = (b0 + k, tag)
                for (m1, o1), (m2, o2) in zip(ha[a0 + k], hb[b0 + k]):
                    n1, n2 = lib.NUM.findall(o1), lib.NUM.findall(o2)
                    if 'rip' in o1 or m1 in ('call', 'jmp') or m1.startswith('j') or len(n1) != len(n2): continue
                    for x, y in zip(n1, n2): fields[int(x, 0)][int(y, 0)] += 1
    return slots, fields, len(a), len(b)

if __name__ == '__main__' and len(sys.argv) > 3 and sys.argv[3] == 'align':
    pass
