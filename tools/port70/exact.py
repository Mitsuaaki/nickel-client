# For every reference function holding a used code address: new-build functions of the same size with identical
# masked bytes. Writes exact.pkl {ref_start: [new_starts]}.
import sys, pickle, bisect, collections
sys.path.insert(0, 'tools')
import port_build as pb
ref = pb.load(sys.argv[1]); new = pb.load(sys.argv[2])
starts = [f[0] for f in ref['funcs']]
used = pb.used_addresses(ref)
need = {}
for v, (sec, where) in used.items():
    if sec != '.text': continue
    i = bisect.bisect_right(starts, v) - 1
    if i >= 0 and ref['funcs'][i][0] <= v < ref['funcs'][i][1]: need.setdefault(ref['funcs'][i], []).append((v, where))
    else: need.setdefault(('leaf', v), []).append((v, where))
bysize = collections.defaultdict(list)
for s, e in new['funcs']: bysize[e - s].append(s)
res = {}
for f in sorted(k for k in need if k[0] != 'leaf'):
    s, e = f; m = pb.masked(ref['rd'], s, e - s)
    res[s] = [c for c in bysize[e - s] if pb.masked(new['rd'], c, e - s) == m]
leaves = [k[1] for k in need if k[0] == 'leaf']
one = sum(1 for v in res.values() if len(v) == 1); many = sum(1 for v in res.values() if len(v) > 1); none = [k for k, v in res.items() if not v]
print('functions', len(res), 'unique', one, 'multi', many, 'none', len(none), 'leaves', len(leaves))
pickle.dump({'res': res, 'need': need}, open(sys.argv[3], 'wb'))
