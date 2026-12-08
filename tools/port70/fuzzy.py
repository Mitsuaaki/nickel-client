# Changed functions: locate them in the new build through aligned neighbours (align.pkl), then rank the functions in a
# window there by mnemonic/operand-kind sequence similarity and by shared constants. Prints the top 3 per function and
# writes fuzzy.pkl {ref_start: [(new_start, new_size, seq_score, const_score), ...]}.
import sys, pickle, re, difflib, collections
sys.path.insert(0, 'tools')
import port_build as pb
ref = pb.load(sys.argv[1]); new = pb.load(sys.argv[2])
A = pickle.load(open(sys.argv[3], 'rb'))['pairs']; E = pickle.load(open(sys.argv[4], 'rb'))
fa, fb = ref['funcs'], new['funcs']
idx_a = {f[0]: i for i, f in enumerate(fa)}
REG = re.compile(r'\b(?:[re]?[abcd]x|[abcd][lh]|[re]?[sd]il?|[re]?[sb]pl?|r\d+[dwb]?|[xyz]mm\d+)\b')
NUM = re.compile(r'0x[0-9a-f]+|\b\d+\b')
def sig(img, s, n):
    seq = []; consts = collections.Counter()
    for _, _, mn, ops in pb.MD.disasm_lite(img['rd'](s, n), s):
        for m in NUM.findall(ops):
            v = int(m, 0)
            if 0x100 <= v < 0x100000 or v > 0x7fffffff: consts[v] += 1
        seq.append(mn + ' ' + NUM.sub('#', REG.sub('R', ops)))
    return seq, consts
def cscore(a, b):
    u = sum((a | b).values()); return sum((a & b).values()) / u if u else 0.0
only = [int(x, 16) for x in sys.argv[7:]]
targets = only or [s for s, v in E['res'].items() if len(v) != 1 and sorted({w for _, w in E['need'][(s, fa[idx_a[s]][1])]}) != ['theme.hpp']]
out = {}
W = int(sys.argv[6]) if len(sys.argv) > 6 else 60
pb.MD.detail = False
for s in targets:
    i = idx_a[s]; e = fa[i][1]
    preds = [A[k] - (k - i) for k in range(i - 80, i + 81) if k in A and k != i]
    c = collections.Counter(preds).most_common(4)
    js = set()
    for p, _ in c: js.update(range(max(0, p - W), min(len(fb), p + W)))
    sa, ca = sig(ref, s, e - s)
    scored = []
    for j in js:
        ns, ne = fb[j]
        if not (0.5 * (e - s) <= ne - ns <= 2 * (e - s) + 16): continue
        sb, cb = sig(new, ns, ne - ns)
        scored.append((difflib.SequenceMatcher(None, sa, sb, autojunk=False).ratio(), cscore(ca, cb), ns, ne - ns))
    scored.sort(reverse=True)
    out[s] = [(x[2], x[3], x[0], x[1]) for x in scored[:3]]
    files = ','.join(sorted({w for _, w in E['need'][(s, e)]}))
    print(hex(s), e - s, files, 'votes', c[0][1] if c else 0, ' | '.join(f'{x[2]:#x} {x[3]} {x[0]:.2f} {x[1]:.2f}' for x in scored[:3]))
pickle.dump(out, open(sys.argv[5], 'wb'))
