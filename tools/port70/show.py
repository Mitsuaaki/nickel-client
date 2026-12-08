import pickle, sys
d = pickle.load(open(sys.argv[1], 'rb'))
res, need = d['res'], d['need']
for k, v in sorted(need.items(), key=lambda kv: (kv[0][0] == 'leaf', kv[0][0] if kv[0][0] != 'leaf' else kv[0][1])):
    if k[0] == 'leaf': print('LEAF', hex(k[1]), sorted({w for _, w in v})); continue
    r = res[k[0]]
    print('OK  ' if len(r) == 1 else ('MULT' if r else 'CHG '), hex(k[0]), k[1] - k[0], sorted({w for _, w in v}), [hex(a) for _, a in [(0, x) for x in r]][:3])
