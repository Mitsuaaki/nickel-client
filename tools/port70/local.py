# Live check of the local player chain on 1.26.70 (game in a world): python tools/port70/local.py <pid>
import sys; sys.path.insert(0, 'tools/port70')
from chain import Game, fnv
g = Game(int(sys.argv[1])); cand = None
game = g.q(g.base + g.G); first = g.q(game + 0x18); second = g.q(first + 0x20); mg = g.q(second + 0x48)
root = mg + 0x30; head = g.q(root + 0x9c8); node = g.q(head + 8); cand = head
for _ in range(128):
    if g.bytes(node + 0x19, 1)[0]: break
    cand = node; node = g.q(node)
c = g.q(cand + 0x40); print('client', hex(c), 'vt', g.rva(g.q(c)))
for oo, eo in ((0x278, 0x288), (0x268, 0x278)):
    owner, ent = g.q(c + oo), g.u32(c + eo); print(f'owner@{oo:#x} {owner:#x} entity@{eo:#x} {ent:#x}')
    if not owner or ent is None or (ent & 0x3ffff) == 0x3ffff: continue
    reg = owner + 0x30
    for name in ('LocalPlayerComponent', 'ActorOwnerComponent'):
        st = g.storage(reg, fnv(name)); print('  storage', name, hex(st) if st else None, 'packed', g.packed(st, ent) if st else None)
    slot = g.element(reg, ent, 'ActorOwnerComponent', 8)
    if slot:
        actor = g.q(slot); print('  actor', hex(actor), 'vt', g.rva(g.q(actor)))
        g.actor = actor; g.reg = reg; g.ent = ent
        if len(sys.argv) > 2: g.dump(actor, int(sys.argv[2], 16))
import math
def floats(p, n=9):
    f = g.f32(p, n)
    return f if f and all(math.isfinite(x) and abs(x) < 1e8 for x in f) else None
if len(sys.argv) > 3:
    for o in range(0x1c0, 0x320, 8):
        p = g.q(g.actor + o)
        if p and p > 0x10000 and not g.inimg(p):
            f = floats(p)
            if f and any(abs(x) > 1 for x in f[:3]): print(f'  actor+{o:#x} -> ' + ' '.join(f'{x:.3f}' for x in f))
