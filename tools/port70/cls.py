# Field map of a class between the reference build and 1.26.70, voted from its virtual functions.
# python tools/port70/cls.py 0xNEW_VTABLE [0xREF_VTABLE]   (the reference vtable is found through the anchors when omitted)
# Only displacements on `this` count (rcx before the first call, and the callee-saved register it is copied to).
# Output: old -> new displacement with votes, then the fitted steps (delta per range). Result cached in build/port70-cls.json.
import sys, re, json, struct, collections, difflib
sys.path.insert(0, 'tools/port70')
import lib, vtab, xref
MEM = re.compile(r'\[(\w+) ([+-]) (0x[0-9a-f]+|\d+)\]')
SAVED = {'rbx', 'rdi', 'rsi', 'rbp', 'r12', 'r13', 'r14', 'r15'}

def this_disps(ins):
    """[(index, displacement)] of the instructions that address [this + d]."""
    alias = {'rcx'}; out = []; called = False
    for k, (_, _, mn, ops) in enumerate(ins):
        m = MEM.search(ops)
        if m and m.group(1) in alias and m.group(2) == '+' and mn != 'lea' or (m and mn == 'lea' and m.group(1) in alias and m.group(2) == '+'):
            out.append((k, int(m.group(3), 0)))
        if mn == 'mov' and ops.endswith(', rcx') and not called and ops.split(',')[0] in SAVED: alias.add(ops.split(',')[0])
        elif mn in ('mov', 'lea', 'xor', 'pop', 'movzx', 'movsxd') and ops.split(',')[0] in alias and ops.split(',')[0] != 'rcx' and k > 30: alias.discard(ops.split(',')[0])
        if mn == 'call': called = True; alias.discard('rcx')
    return out

def find_ref(nv):
    ref, new = lib.imgs(); inv = {v: k for k, v in lib._s['A'].items()}
    im = xref.Img(str(lib.REF_EXE)); votes = collections.Counter()
    for i, f in enumerate(vtab.table(new, vtab.NB, nv, 60)):
        j = lib._s['sb'].index(f) if f in set(lib._s['sb']) else None
        if j is None or j not in inv: continue
        rf = ref['funcs'][inv[j]][0]
        for s in im.ptr_refs(rf):
            vt, idx, _ = im.vtable(s)
            if abs(idx - i) <= 12: votes[vt] += 1
    return votes.most_common(4)

def find_new(rv):
    ref, new = lib.imgs(); im = xref.Img(str(lib.NEW_EXE)); votes = collections.Counter()
    for i, f in enumerate(vtab.table(ref, vtab.RB, rv, 60)):
        m = lib.match(f) if lib.func_of('ref', f) and lib.func_of('ref', f)[0] == f else None
        if not m or m[1] < 0.8: continue
        for s in im.ptr_refs(m[0]):
            vt, idx, _ = im.vtable(s)
            if abs(idx - i) <= 12: votes[vt] += 1
    return votes.most_common(4)

def fields(rv, nv):
    ref, new = lib.imgs(); slots, _, na, nb = vtab.align(rv, nv)
    a = vtab.table(ref, vtab.RB, rv, 4000); b = vtab.table(new, vtab.NB, nv, 4000)
    votes = collections.defaultdict(collections.Counter)
    for i, (j, tag) in slots.items():
        fa, fb = lib.func_of('ref', a[i]), lib.func_of('new', b[j])
        if not fa or not fb or fa[0] != a[i] or fb[0] != b[j] or fa[1] - fa[0] > 6000: continue
        ia, ib = lib.insns('ref', *fa), lib.insns('new', *fb)
        da, db = dict(this_disps(ia)), dict(this_disps(ib))
        sm = difflib.SequenceMatcher(None, [lib.norm(x[2], x[3]) for x in ia], [lib.norm(x[2], x[3]) for x in ib], autojunk=False)
        for t, a0, a1, b0, b1 in sm.get_opcodes():
            if t != 'equal': continue
            for k in range(a1 - a0):
                if a0 + k in da and b0 + k in db: votes[da[a0 + k]][db[b0 + k]] += 1
    return votes, na, nb, slots

if __name__ == '__main__':
    nv = int(sys.argv[1], 16)
    if len(sys.argv) > 2: rv = int(sys.argv[2], 16)
    else:
        c = find_ref(nv); print('reference vtable candidates', [(hex(v), n) for v, n in c]); rv = c[0][0]
    votes, na, nb, slots = fields(rv, nv); print(f'ref vtable {rv:#x} ({na} slots) new {nv:#x} ({nb} slots), {len(slots)} aligned')
    out = {}
    for o in sorted(votes):
        (n, c), tot = votes[o].most_common(1)[0], sum(votes[o].values())
        out[hex(o)] = [hex(n), c, tot]
        print(f'  {o:#6x} -> {n:#6x} ({n - o:+#x})  {c}/{tot}' + ('' if c == tot else '  ' + str({hex(k): v for k, v in votes[o].items()})))
    p = lib.ROOT / 'build/port70-cls.json'; d = json.loads(p.read_text()) if p.exists() else {}
    d[hex(nv)] = {'ref': hex(rv), 'slots': {str(k): v[0] for k, v in slots.items()}, 'fields': out}
    import os, tempfile
    try: d = {**json.loads(p.read_text()), hex(nv): d[hex(nv)]}   # another run may have written meanwhile
    except Exception: pass
    fd, tmp = tempfile.mkstemp(dir=str(p.parent), suffix='.tmp')
    with os.fdopen(fd, 'w') as f: f.write(json.dumps(d))
    os.replace(tmp, p)
    lib.save()
