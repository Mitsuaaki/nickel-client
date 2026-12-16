"""Carry the ported addresses of a recompiled build (1.26.70.3) over to a later build compiled from almost the same code
(a hotfix such as 1.26.71.1), offline, the way native/game_resolve.hpp adapts such a build at run time.

python tools/port_relink.py <base Minecraft.Windows.exe> <base name> <new Minecraft.Windows.exe> <new name>
    e.g. tools/port_relink.py <1.26.70.3 exe> 1.26.70.3 <1.26.71.1 exe> 1.26.71.1

Reads native/generated_build_<base ident>.hpp (kPoints: reference -> base code addresses, kData: reference -> base
data addresses). For each base code address:
- inside a function of the base build's exception table (.pdata): the new build's function of the same size whose
  bytes are equal once rel32 branch targets and RIP-relative displacements are masked (masked() below, as tools/port_build.py does),
  searched near the address; several identical copies are told apart by the shift of the nearest unique neighbour;
- outside (leaf function or padding): moved by the shift of the functions around it, compared up to the first ret.
Each data address is read from the new build's copy of up to six base-build instructions that point at it; every
copy must agree. Any address that cannot be carried over stops the tool (that function changed: port it by hand).
Writes native/generated_build_<new name>.hpp in tools/port_map.py's format: the base header's kConstants and kUnported
unchanged, kRanges / kPoints / kData with the new addresses, kCode with the new build's bytes. The reference build's
executable is not needed.
"""
import bisect
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import port_build  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
WINDOW = 0x200000   # how far a function may have moved


def masked(rd, start, length=None, until_ret=False):
    """port_build.masked(), with every RIP-relative displacement masked: capstone gives no displacement offset for some
    SSE forms (pcmpeqb / movdqa / paddq / pmuludq / movupd xmm, [rip+disp]), which port_build.masked() then compares."""
    out = []
    for ins in port_build.MD.disasm(rd(start, length or 0x400), start):
        by = bytearray(ins.bytes)
        if 'rip' in ins.op_str:
            at = ins.disp_offset if ins.disp_size == 4 and ins.disp_offset else bytes(by).rfind((ins.disp & 0xffffffff).to_bytes(4, 'little'))
            if at > 0:
                for k in range(4): by[at + k] = 0
        if ins.imm_size and ins.imm_offset and (ins.group(port_build.capstone.x86.X86_GRP_JUMP) or ins.group(port_build.capstone.x86.X86_GRP_CALL)) and ins.operands and ins.operands[0].type == port_build.capstone.x86.X86_OP_IMM:
            for k in range(ins.imm_size): by[ins.imm_offset + k] = 0
        out.append(bytes(by))
        if until_ret and (ins.mnemonic in ('ret', 'int3') or len(out) >= 64): break
    return out


def table(text, name):
    body = text.split(f'{name}[]={{')[1].split('};')[0]
    return {int(a, 16): int(b, 16) for a, b in re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}', body)}


def main():
    base, ident, new, name = port_build.load(sys.argv[1]), sys.argv[2].replace('.', '_'), port_build.load(sys.argv[3]), sys.argv[4]
    nident = name.replace('.', '_')
    header = (ROOT / 'native' / f'generated_build_{ident}.hpp').read_text(encoding='utf-8')
    points, data = table(header, f'kPoints_{ident}'), table(header, f'kData_{ident}')
    bstarts = [f[0] for f in base['funcs']]
    by_size = defaultdict(list)
    for s, e in new['funcs']: by_size[e - s].append(s)
    for v in by_size.values(): v.sort()
    cache = {}

    def matches(i):   # new-build starts of the functions identical to base function i, near it
        if i in cache: return cache[i]
        fb, fe = base['funcs'][i]; size = fe - fb; want = masked(base['rd'], fb, size); raw = base['rd'](fb, size)
        cands = by_size.get(size, []); lo = bisect.bisect_left(cands, fb - WINDOW); hi = bisect.bisect_right(cands, fb + WINDOW)
        found = [c for c in cands[lo:hi] if new['rd'](c, size) == raw or masked(new['rd'], c, size) == want]
        cache[i] = found; return found

    def shift_near(i):   # shift of the nearest base function with exactly one identical copy
        for d in range(1, 64):
            for k in (i - d, i + d):
                if 0 <= k < len(base['funcs']):
                    m = matches(k)
                    if len(m) == 1: return m[0] - base['funcs'][k][0]
        return None

    def carry(addr):
        i = bisect.bisect_right(bstarts, addr) - 1
        if i >= 0 and base['funcs'][i][0] <= addr < base['funcs'][i][1]:
            m = matches(i)
            if not m: return None, 'function changed or not found'
            if len(m) > 1:
                s = shift_near(i)
                m = [c for c in m if s is not None and c - base['funcs'][i][0] == s]
                if len(m) != 1: return None, 'several identical copies, no neighbour decides'
            return m[0] + (addr - base['funcs'][i][0]), None
        want = masked(base['rd'], addr, until_ret=True)
        for k in (i, i + 1):
            if 0 <= k < len(base['funcs']) and len(matches(k)) == 1:
                d = matches(k)[0] - base['funcs'][k][0]
                if masked(new['rd'], addr + d, until_ret=True) == want: return addr + d, None
        return None, 'leaf code differs'

    code_map, data_map, failures = {}, {}, []
    for ref, b in sorted(points.items()):
        n, why = carry(b)
        if n is None: failures.append(f'code 0x{ref:x} (base 0x{b:x}): {why}')
        else: code_map[ref] = n
    xrefs = port_build.data_xrefs(base, set(data.values()))
    for ref, b in sorted(data.items()):
        got = set()
        for site in xrefs.get(b, [])[:6]:
            n, _ = carry(site)
            if n is None: continue
            ins = next(port_build.MD.disasm(new['rd'](n, 16), n), None)
            if ins and ins.disp_size: got.add(ins.address + ins.size + ins.disp)
        if len(got) == 1: data_map[ref] = got.pop()
        else: failures.append(f'data 0x{ref:x} (base 0x{b:x}): {"no copy of an instruction pointing at it" if not got else "copies disagree " + str([hex(g) for g in sorted(got)])}')
    for f in failures: print('FAIL', f)
    if failures: sys.exit(1)
    lo, size = new['secs']['.text'][0], new['secs']['.text'][1]
    if any(not lo <= n < lo + size for n in code_map.values()): sys.exit('a carried code address is outside the new build\'s code')
    keep = lambda n: header.split(f'{n}_{ident}[]=')[1].split(';')[0]   # noqa: E731
    rows = sorted((n, new['rd'](n, 32)) for n in set(code_map.values()))
    lines = [f'// Generated by tools/port_relink.py from generated_build_{ident}.hpp: Nickel addresses of the reference build (1.26.62.1) -> {name},',
             f'// the {sys.argv[2]} addresses carried over to the identical functions of {name}. Do not edit. Code: one range per ported',
             '// address; kCode: the new build\'s bytes there; kUnported: addresses Nickel uses that are not ported yet (what uses them stays off).',
             '#pragma once', 'namespace game {',
             f'inline constexpr RvaRange kRanges_{nident}[]={{' + ','.join(f'{{0x{a:x}u,0x{a + 1:x}u,{n - a}}}' for a, n in sorted(code_map.items())) + '};',
             f'inline constexpr RvaPair kData_{nident}[]={{' + ','.join(f'{{0x{a:x}u,0x{b:x}u}}' for a, b in sorted(data_map.items())) + '};',
             f'inline constexpr RvaPair kPoints_{nident}[]={{' + ','.join(f'{{0x{a:x}u,0x{b:x}u}}' for a, b in sorted(code_map.items())) + '};',
             f'inline constexpr uint32_t kConstants_{nident}[]=' + keep('kConstants') + ';   // not addresses',
             f'inline constexpr uint32_t kUnported_{nident}[]=' + keep('kUnported') + ';',
             f'inline constexpr CodeBytes kCode_{nident}[]={{' + ','.join(f'{{0x{n:x}u,{{' + ','.join(str(b) for b in by) + '}}' for n, by in rows) + '};',
             '}', '']
    out = ROOT / 'native' / f'generated_build_{nident}.hpp'
    out.write_text('\n'.join(lines), encoding='utf-8', newline='\n')
    print(f'{out.name}: {len(code_map)} code points, {len(data_map)} data pairs carried over from {sys.argv[2]}')


if __name__ == '__main__':
    main()
