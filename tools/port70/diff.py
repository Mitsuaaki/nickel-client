import sys, difflib
sys.path.insert(0, 'tools')
import port_build as pb
ref = pb.load(sys.argv[1]); new = pb.load(sys.argv[2])
a, b = int(sys.argv[3], 16), int(sys.argv[4], 16); n = int(sys.argv[5]) if len(sys.argv) > 5 else 0x400
fa = dict(ref['funcs']); fb = dict(new['funcs'])
def lst(img, s, e):
    return [f'{i.mnemonic} {i.op_str}' for i in pb.MD.disasm(img['rd'](s, e - s), s)]
def norm(x):
    import re
    return re.sub(r'0x[0-9a-f]{5,}', 'ADDR', x)
la, lb = lst(ref, a, fa.get(a, a + n)), lst(new, b, fb.get(b, b + n))
for l in difflib.unified_diff([norm(x) for x in la], [norm(x) for x in lb], lineterm='', n=0): print(l)
