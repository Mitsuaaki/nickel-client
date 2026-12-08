# Command line of the 1.26.70 port (reference build 1.26.62 -> 1.26.70). All addresses are RVAs in hex.
#   f.py fn 0xREF [...]            the 1.26.70 function of a reference function start (or of any address inside one):
#                                  new start, scores [sequence, margin over the runner-up, constants], sizes, first instructions
#   f.py site 0xREF_INSN [...]     the 1.26.70 instruction matching one reference instruction ('equal' = inside a run both
#                                  functions share, reliable; 'replace' = only its position in a changed run, check by eye)
#   f.py disp 0xREF_FUNC 0xDISP    every instruction of the reference function using displacement/immediate DISP, each with
#                                  its 1.26.70 instruction: how a field offset used by that function moved
#   f.py dis ref|new 0xADDR [n]    disassemble n instructions (default 40)
#   f.py diff 0xREF_FUNC           instruction diff of a reference function and its 1.26.70 match (addresses masked)
#   f.py data 0xREF_DATA [...]     the 1.26.70 address of a global (.rdata/.data), voted by the code that points at it
#   f.py vt ref 0xREF_VTABLE       the 1.26.70 vtable of a reference vtable (candidates with votes)
#   f.py vt new 0xNEW_VTABLE       the reference vtable of a 1.26.70 vtable
#   f.py xref ref|new 0xADDR       who references a function: call/jmp/lea sites and vtable slots
import sys, re, subprocess, difflib
sys.path.insert(0, 'tools/port70')
import lib
cmd, args = sys.argv[1], sys.argv[2:]
def head(which, a, n=4): return '; '.join(f'{x[2]} {x[3]}' for x in list(lib.pb.MD.disasm_lite(lib.imgs()[0 if which == 'ref' else 1]['rd'](a, 64), a))[:n])
if cmd == 'fn':
    for a in args:
        a = int(a, 16); f = lib.func_of('ref', a)
        if not f: print(hex(a), 'is not inside a function of the exception table (a leaf: match it by hand with dis / xref)'); continue
        m = lib.match(f[0])
        if not m: print(hex(a), 'no candidate'); continue
        g = lib.func_of('new', m[0]); warn = '' if m[1] >= 0.85 and m[2] >= 0.1 else '   <-- weak match: check with diff'
        print(f'{f[0]:#x} (size {f[1]-f[0]}) -> {m[0]:#x} (size {g[1]-g[0]}) scores {m[1:]}{warn}' + (f'   [{a:#x} is at +{a-f[0]:#x}: use site for an inner address]' if a != f[0] else ''))
        print('   ref:', head('ref', f[0])); print('   new:', head('new', m[0]))
elif cmd == 'site':
    for a in args:
        r = lib.site(int(a, 16)); print(a, '->', (hex(r[0]) if r and r[0] else None, *r[1:]) if r else None)
elif cmd == 'disp':
    f = lib.func_of('ref', int(args[0], 16)); want = int(args[1], 16)
    for x in lib.insns('ref', *f):
        if any(int(n, 0) == want for n in lib.NUM.findall(x[3])) and 'rip' not in x[3]:
            r = lib.site(x[0]); print(f'{x[0]:#x} {x[2]} {x[3]}  ->  ' + (f'{r[0]:#x} [{r[1]}] {r[3]}' if r and r[0] else f'unmatched ({r[1] if r else None})'))
elif cmd == 'dis':
    a = int(args[1], 16); n = int(args[2]) if len(args) > 2 else 40
    for x in list(lib.pb.MD.disasm_lite(lib.imgs()[0 if args[0] == 'ref' else 1]['rd'](a, n * 15), a))[:n]: print(f'{x[0]:#x} {x[2]} {x[3]}')
elif cmd == 'diff':
    f = lib.func_of('ref', int(args[0], 16)); m = lib.match(f[0]); g = lib.func_of('new', m[0])
    mask = lambda t: re.sub(r'0x[0-9a-f]{5,}', 'ADDR', t)
    la = [mask(f'{x[2]} {x[3]}') for x in lib.insns('ref', *f)]; lb = [mask(f'{x[2]} {x[3]}') for x in lib.insns('new', *g)]
    print(f'{f[0]:#x} -> {m[0]:#x} {m[1:]}: {len(la)} / {len(lb)} instructions')
    for l in difflib.unified_diff(la, lb, lineterm='', n=1): print(l)
elif cmd == 'data': lib.save(); sys.exit(subprocess.call([sys.executable, 'tools/port70/data.py'] + args))
elif cmd == 'vt':
    import cls
    for v, n in (cls.find_new if args[0] == 'ref' else cls.find_ref)(int(args[1], 16)): print(hex(v), n, 'votes')
elif cmd == 'xref': lib.save(); sys.exit(subprocess.call([sys.executable, 'tools/port70/xref.py', str(lib.REF_EXE if args[0] == 'ref' else lib.NEW_EXE)] + args[1:]))
lib.save()
