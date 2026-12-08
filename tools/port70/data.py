# Port data addresses (.rdata / .data globals): the reference instructions that point at each one (RIP-relative), mapped
# to the matching instruction of the matched function in 1.26.70, give the new address. Each address is voted by up to
# 8 sites. python tools/port70/data.py [0xADDR ...]   (default: every data address written in native/)
import collections, re, sys
sys.path.insert(0, 'tools/port70')
import lib
pb = lib.pb
ref, new = lib.imgs()
used = pb.used_addresses(ref)
targets = [int(a, 16) for a in sys.argv[1:]] or sorted(v for v, (sec, _) in used.items() if sec != '.text')
RIP = re.compile(r'\[rip ([+-]) (0x[0-9a-f]+|\d+)\]')
def target(rva, which):
    f = lib.func_of(which, rva)   # rva may point inside the instruction (after a prefix)
    ins = next((x for x in lib.insns(which, *f) if x[0] <= rva < x[0] + x[1]), None) if f else None
    m = RIP.search(ins[3]) if ins else None
    return ins[0] + ins[1] + (1 if m.group(1) == '+' else -1) * int(m.group(2), 0) if m else None
pb.MD.detail = True; XR = pb.data_xrefs(ref, set(targets)); pb.MD.detail = False
for t, sites in XR.items():
    votes = collections.Counter(); seen = 0
    for st in sites:
        if seen >= 8: break
        f = lib.func_of('ref', st)
        if not f or f[1] - f[0] > 12000: continue
        m = lib.match(f[0])
        if not m or m[1] < 0.85: continue
        r = lib.site(st)
        if not r or not r[0]: continue
        off = t - target(st, 'ref'); n = target(r[0], 'new')
        if n is not None: votes[n + off] += 1; seen += 1
    print(hex(t), used.get(t, ('', ''))[1], len(sites), 'refs ->', [(hex(a), c) for a, c in votes.most_common(3)])
lib.save()
