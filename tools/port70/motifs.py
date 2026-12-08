# Port the 265 field/vtable offsets of the original client's signature table (Artemis folder, signatures-motifs.json):
# each entry names the reference instruction that carries the value; the matching instruction of the matched function
# in 1.26.70 gives the new value. Writes reports/port-1.26.70/offsets.json.
import json, re, sys
sys.path.insert(0, 'tools/port70')
import lib
d = json.load(open(sys.argv[1], encoding='utf-8'))['entries']
pat = json.load(open('reports/port-1.26.70/artemis-motifs-70.json'))
out = {}
def val(text, old):
    nums = [int(x, 0) for x in lib.NUM.findall(text)]
    return nums
for k, e in sorted(d.items(), key=lambda kv: int(kv[1]['function_rva'], 16)):
    s = int(e['site_rva'], 16); f = int(e['function_rva'], 16); old = int(e['value'], 16)
    m = lib.match(f); r = lib.site(s) if m else None
    new = None; why = 'no function'
    if r and r[0]:
        a, b = val(r[2], old), val(r[3], old)
        why = r[1]
        if old in a and len(a) == len(b): new = b[a.index(old)]
        else: why += ' operand?'
    elif r: why = 'unaligned ' + r[1]
    p = pat.get(k, {}); pv = int(p['got'], 16) if p.get('matches') == 1 and 'got' in p else None
    out[k] = {'old': hex(old), 'new': hex(new) if new is not None else None, 'how': why, 'pattern': hex(pv) if pv is not None else None,
              'fn': e['function_rva'], 'fn_new': hex(m[0]) if m else None, 'score': m[1:] if m else None, 'ref_ins': e['instruction'], 'new_ins': r[3] if r else None}
    flag = '' if new == old else ('CHANGED' if new is not None else 'UNRESOLVED')
    agree = '' if pv is None or new is None else ('pat=ok' if pv == new else f'pat={pv:#x}!')
    lib.save() if len(out) % 20 == 0 else None
    print(k, hex(old), '->', hex(new) if new is not None else None, why, m[1:] if m else None, agree, flag, '|', e['instruction'], '=>', r[3] if r else None, flush=True)
lib.save()
json.dump(out, open('reports/port-1.26.70/offsets.json', 'w'), indent=1)
