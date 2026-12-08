# Shared helpers of the 1.26.70 port: match a reference-build function to the new build (neighbour vote in .pdata +
# instruction similarity) and map one instruction of it to the matching instruction of the new function.
# The reference and new executables are fixed below; results are cached in build/port70-cache.json.
import bisect, collections, difflib, json, pickle, re, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
import port_build as pb
pb.MD.detail = False
REF_EXE = ROOT / 'sources/minecraft/Minecraft.Windows.exe.ANALYSIS_ONLY'
NEW_EXE = ROOT / 'build/ingame/mc-1.26.70/Minecraft.Windows.exe'
CACHE = ROOT / 'build/port70-cache.json'
ALIGN = ROOT / 'build/port70-align.pkl'
REG = re.compile(r'\b(?:[re]?[abcd]x|[abcd][lh]|[re]?[sd]il?|[re]?[sb]pl?|r\d+[dwb]?|[xyz]mm\d+)\b')
NUM = re.compile(r'0x[0-9a-f]+|\b\d+\b')
_s = {}

def imgs():
    if 'ref' not in _s:
        _s['ref'] = pb.load(str(REF_EXE)); _s['new'] = pb.load(str(NEW_EXE))
        _s['sa'] = [f[0] for f in _s['ref']['funcs']]; _s['sb'] = [f[0] for f in _s['new']['funcs']]
        _s['A'] = pickle.load(open(ALIGN, 'rb'))['pairs']
        _s['cache'] = json.loads(CACHE.read_text()) if CACHE.exists() else {}
    return _s['ref'], _s['new']

def save():
    # several port70 tools may run at once: merge with what is on disk and replace the file in one step
    if 'cache' not in _s: return   # nothing was loaded, nothing to write
    import os, tempfile
    try: disk = json.loads(CACHE.read_text())
    except Exception: disk = {}
    disk.update(_s['cache'])
    fd, tmp = tempfile.mkstemp(dir=str(CACHE.parent), suffix='.tmp')
    with os.fdopen(fd, 'w') as f: f.write(json.dumps(disk, indent=0))
    os.replace(tmp, CACHE)

def func_of(which, rva):
    imgs(); fs = _s[which]['funcs']; st = _s['sa' if which == 'ref' else 'sb']
    k = bisect.bisect_right(st, rva) - 1
    return fs[k] if k >= 0 and fs[k][0] <= rva < fs[k][1] else None

def insns(which, s, e):
    imgs(); return list(pb.MD.disasm_lite(_s[which]['rd'](s, e - s), s))

def norm(mn, ops):
    return mn + ' ' + NUM.sub('#', REG.sub('R', ops))

def feat(ins):
    c = collections.Counter()
    for _, _, _, ops in ins:
        for m in NUM.findall(ops):
            v = int(m, 0)
            if 0x100 <= v < 0x100000 or v > 0x7fffffff: c[v] += 1
    return c

def match(ref_start, window=60, force=False):
    """(new_start, seq_score, margin, const_score) of the new-build function for a reference function start, or None."""
    ref, new = imgs(); key = hex(ref_start)
    if key in _s['cache'] and not force: return _s['cache'][key]
    fa, fb, A = ref['funcs'], new['funcs'], _s['A']
    i = bisect.bisect_left(_s['sa'], ref_start)
    if i >= len(fa) or fa[i][0] != ref_start: return None
    s, e = fa[i]
    preds = [A[k] - (k - i) for k in range(i - 80, i + 81) if k in A and k != i]
    js = set()
    for p, _ in collections.Counter(preds).most_common(4): js.update(range(max(0, p - window), min(len(fb), p + window)))
    ia = insns('ref', s, e); sa = [norm(x[2], x[3]) for x in ia]; ca = feat(ia); scored = []
    quick = []   # cheap multiset similarity first; the exact sequence ratio only for the best few
    sm = difflib.SequenceMatcher(None, autojunk=len(sa) > 1200); sm.set_seq2(sa)
    for j in js:
        ns, ne = fb[j]
        if not (0.5 * (e - s) <= ne - ns <= 2 * (e - s) + 16): continue
        ib = insns('new', ns, ne); sb = [norm(x[2], x[3]) for x in ib]
        sm.set_seq1(sb); quick.append((sm.quick_ratio(), ns, sb, ib))
    quick.sort(key=lambda x: -x[0])
    for q, ns, sb, ib in quick[:4 if len(sa) > 1500 else 12]:
        sm.set_seq1(sb); r = sm.ratio()
        cb = feat(ib); u = sum((ca | cb).values())
        scored.append((r, sum((ca & cb).values()) / u if u else 0.0, ns))
    scored.sort(reverse=True)
    out = [scored[0][2], round(scored[0][0], 3), round(scored[0][0] - (scored[1][0] if len(scored) > 1 else 0), 3), round(scored[0][1], 3)] if scored else None
    _s['cache'][key] = out
    return out

def site(ref_rva, new_start=None):
    """Map the instruction at ref_rva to the new build: (new_rva, kind, ref_text, new_text); kind 'equal' when the
    instruction sits in a run both functions share, 'replace' when only its position in a changed run matches."""
    f = func_of('ref', ref_rva)
    if not f: return None
    if new_start is None:
        m = match(f[0])
        if not m: return None
        new_start = m[0]
    g = func_of('new', new_start)
    ia, ib = insns('ref', *f), insns('new', *g)
    k = next((n for n, x in enumerate(ia) if x[0] <= ref_rva < x[0] + x[1]), None)   # also an address inside the instruction
    if k is None: return None
    ck = (f[0], g[0])
    if _s.get('ops_key') != ck:   # several sites of one function: align once
        sm = difflib.SequenceMatcher(None, [norm(x[2], x[3]) for x in ia], [norm(x[2], x[3]) for x in ib], autojunk=len(ia) > 1200)
        _s['ops_key'] = ck; _s['ops'] = sm.get_opcodes()
    for tag, a0, a1, b0, b1 in _s['ops']:
        if a0 <= k < a1:
            if tag == 'equal' or (tag == 'replace' and a1 - a0 == b1 - b0):
                y = ib[b0 + (k - a0)]
                return y[0], tag, f'{ia[k][2]} {ia[k][3]}', f'{y[2]} {y[3]}'
            return None, tag, f'{ia[k][2]} {ia[k][3]}', None
    return None
