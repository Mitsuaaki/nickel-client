import pickle, sys
d = pickle.load(open(sys.argv[1], 'rb'))
n = 0
for k, v in sorted((k, v) for k, v in d['need'].items() if k[0] != 'leaf'):
    ins = sorted({a for a, _ in v if a != k[0]})
    files = sorted({w for _, w in v})
    if files == ['theme.hpp']: continue
    if ins: n += len(ins); print(hex(k[0]), files, [hex(a - k[0]) for a in ins])
print('interior points', n)
leaves = sorted((k[1], sorted({w for _, w in v})) for k, v in d['need'].items() if k[0] == 'leaf')
import collections
print(collections.Counter(w for _, ws in leaves for w in ws))
