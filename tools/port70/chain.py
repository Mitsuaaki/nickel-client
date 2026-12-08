# Live check of Nickel's core chain (game_read.hpp) with 1.26.70 offsets: client instance, registry, local actor.
# from chain import Game; g = Game(pid); client, registry, entity, actor = g.local(); g.element(registry, entity, 'Name', stride)
import sys; sys.path.insert(0, 'tools/port70')
from live import Live
def fnv(t):
    v = 2166136261
    for c in t.encode(): v = ((v ^ c) * 16777619) & 0xffffffff
    return v
class Game(Live):
    G = 0x139586a0
    def client(self):
        game = self.q(self.base + self.G); first = self.q(game + 0x18); second = self.q(first + 0x20); third = self.q(second + 0x48)
        self.mg = third; root = third + 0x30; head = self.q(root + 0x9c8); node = self.q(head + 8); cand = head
        for _ in range(128):
            if self.bytes(node + 0x19, 1)[0]: break
            cand = node; node = self.q(node)
        return self.q(cand + 0x40)   # main ClientInstance object (node+0x38 is one of its interfaces in 1.26.70)
    def local(self):
        """(client, registry, entity, actor) of the local player, or None outside a world."""
        c = self.client(); owner, ent = self.q(c + 0x278), self.u32(c + 0x288)
        if not owner or ent is None or (ent & 0x3ffff) == 0x3ffff: return None
        slot = self.element(owner + 0x30, ent, 'ActorOwnerComponent', 8)
        return (c, owner + 0x30, ent, self.q(slot)) if slot else None
    def storage(self, reg, typ):
        b, e, table, stop = self.q(reg + 0x48), self.q(reg + 0x50), self.q(reg + 0x68), self.q(reg + 0x70)
        if None in (b, e, table, stop) or e < b or (e - b) % 8: return None
        n = (e - b) // 8
        if not n or n & (n - 1): return None
        cell = b + ((n - 1) & typ) * 8
        for _ in range(4096):
            i = self.q(cell)
            if i is None or i == 2**64 - 1 or i > 1048576: return None
            node = table + i * 0x20
            if self.u32(node + 8) == typ: return self.q(node + 0x10)
            cell = node
    def packed(self, st, ent):
        sp, e = self.q(st + 8), self.q(st + 0x10); page = (ent & 0x3ffff) >> 11
        if sp is None or page >= (e - sp) // 8: return None
        p = self.q(sp + page * 8)
        if not p: return None
        v = self.u32(p + (ent & 0x7ff) * 4)
        return None if (v ^ (ent & 0xfffc0000)) > 0x3fffe else v
    def element(self, reg, ent, comp, stride):
        st = self.storage(reg, fnv(comp))
        if not st: return None
        pk = self.packed(st, ent)
        if pk is None: return None
        pages = self.q(st + 0x50); page = self.q(pages + ((pk >> 4) & 0x3ff8))
        return page + (pk & 0x7f) * stride if page else None
if __name__ == '__main__':
    g = Game(int(sys.argv[1]) if len(sys.argv) > 1 else None); c = g.client(); print('MinecraftGame', hex(g.mg), 'client', hex(c or 0), 'vt', g.rva(g.q(c)) if c else None)
    for o in range(0x240, 0x2a0, 8): print('  client+%#x %#x' % (o, g.q(c + o) or 0))
