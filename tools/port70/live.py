# Read-only view of the running Minecraft (ReadProcessMemory): follow pointer chains to check object offsets live.
# from live import Live; g = Live(); g.q(addr) / g.u32 / g.f32 / g.bytes / g.str; g.base is the image base.
import ctypes, ctypes.wintypes as w, struct, subprocess
k = ctypes.WinDLL('kernel32', use_last_error=True); ps = ctypes.WinDLL('psapi', use_last_error=True)
k.OpenProcess.restype = w.HANDLE; k.ReadProcessMemory.argtypes = [w.HANDLE, ctypes.c_uint64, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
ps.EnumProcessModules.argtypes = [w.HANDLE, ctypes.POINTER(ctypes.c_uint64), w.DWORD, ctypes.POINTER(w.DWORD)]

class Live:
    def __init__(self, pid=None):
        if pid is None:
            out = subprocess.check_output('tasklist /FI "IMAGENAME eq Minecraft.Windows.exe" /FO CSV /NH', shell=True).decode(errors='replace')
            pid = int(out.split(',')[1].strip('"'))
        self.pid = pid; self.h = k.OpenProcess(0x0410, False, pid)   # QUERY_INFORMATION | VM_READ
        if not self.h: raise OSError(ctypes.get_last_error(), 'OpenProcess')
        mods = (ctypes.c_uint64 * 1)(); need = w.DWORD()
        ps.EnumProcessModules(self.h, mods, 8, ctypes.byref(need)); self.base = mods[0]
        e = self.u32(self.base + 0x3c); self.size = self.u32(self.base + e + 24 + 56)
    def bytes(self, a, n):
        buf = ctypes.create_string_buffer(n); got = ctypes.c_size_t()
        return buf.raw[:got.value] if k.ReadProcessMemory(self.h, a, buf, n, ctypes.byref(got)) else b''
    def q(self, a):
        b = self.bytes(a, 8); return struct.unpack('<Q', b)[0] if len(b) == 8 else None
    def u32(self, a):
        b = self.bytes(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else None
    def f32(self, a, n=1):
        b = self.bytes(a, 4 * n); return struct.unpack(f'<{n}f', b) if len(b) == 4 * n else None
    def inimg(self, v): return v is not None and self.base <= v < self.base + self.size
    def rva(self, v): return hex(v - self.base) if self.inimg(v) else None
    def str(self, a):   # MSVC std::string at a
        size, cap = self.q(a + 0x10), self.q(a + 0x18)
        if size is None or cap is None or size > cap or size > 4096: return None
        p = self.q(a) if cap > 15 else a
        return self.bytes(p, size).decode(errors='replace')
    def dump(self, a, n=0x80):
        for o in range(0, n, 8):
            v = self.q(a + o)
            if v is None: print(f'  +{o:#05x} <unreadable>'); break
            vt = self.q(v) if v and v > 0x10000 else None
            print(f'  +{o:#05x} {v:#018x}' + (f'  code/data {self.rva(v)}' if self.inimg(v) else '') + (f'  -> vt {self.rva(vt)}' if self.inimg(vt) else ''))
