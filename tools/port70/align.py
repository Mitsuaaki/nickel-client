# Global alignment of .pdata functions between ref and new: unique size 6-grams as anchors, LIS for order, then
# local size alignment between anchors. Saves pairs to align.pkl.
import sys, pickle, bisect
sys.path.insert(0, 'tools')
import port_build as pb
ref = pb.load(sys.argv[1]); new = pb.load(sys.argv[2])
fa, fb = ref['funcs'], new['funcs']
sa = [e - s for s, e in fa]; sb = [e - s for s, e in fb]
print(len(fa), len(fb))
K = 6
def grams(s):
    d = {}
    for i in range(len(s) - K):
        g = tuple(s[i:i + K]); d[g] = -1 if g in d else i
    return d
ga, gb = grams(sa), grams(sb)
anchors = sorted((i, gb[g]) for g, i in ga.items() if i >= 0 and gb.get(g, -1) >= 0)
# LIS on j
tails = []; tidx = []; prev = [-1] * len(anchors)
for k, (i, j) in enumerate(anchors):
    p = bisect.bisect_left(tails, j)
    if p == len(tails): tails.append(j); tidx.append(k)
    else: tails[p] = j; tidx[p] = k
    prev[k] = tidx[p - 1] if p else -1
seq = anchors  # all unique 6-grams: block moves between builds break a global order
print('anchors', len(anchors), 'kept', len(seq))
pairs = {}
for i, j in seq:
    for t in range(K): pairs[i + t] = j + t
# fill gaps between anchors by equal-size sequential alignment from both ends
for a in sorted(pairs):
    i, j = a + 1, pairs[a] + 1
    while i < len(sa) and j < len(sb) and i not in pairs and sa[i] == sb[j]: pairs[i] = j; i += 1; j += 1
for a in sorted(pairs, reverse=True):
    i, j = a - 1, pairs[a] - 1
    while i >= 0 and j >= 0 and i not in pairs and sa[i] == sb[j]: pairs[i] = j; i -= 1; j -= 1
print('paired', len(pairs), 'of', len(fa))
pickle.dump({'pairs': pairs}, open(sys.argv[3], 'wb'))
