"""Fail when Nickel.Overlay.dll could be refused by Windows because of the Direct3D 12 file of the player's game.

d3d12.lib binds D3D12CreateDevice by ordinal (101). Where the d3d12.dll found by the game is not the Windows one, that
ordinal is missing and Windows refuses to load a DLL that imports it ("the ordinal 101 could not be located in the
dynamic link library ...Nickel.Overlay.dll"). The overlay looks the d3d12.dll functions up by name when it calls them
(Export12 in native/overlay.cpp), so:

  - the DLL must not import anything from d3d12.dll;
  - no import may be bound by ordinal, except from the Windows libraries whose import libraries always do so.

  python tools/check_overlay_imports.py build/Release/Nickel.Overlay.dll
"""
import struct
import sys
from pathlib import Path

ORDINALS_ALLOWED = {"ws2_32.dll", "oleaut32.dll"}   # bound by ordinal by their own import libraries, never replaced
NOT_IMPORTED = {"d3d12.dll"}


def imports(data):
    """{dll name: [function name or '#ordinal', ...]} of a 64-bit PE image."""
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a PE image")
    count, optional_size = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    optional = pe + 24
    if struct.unpack_from("<H", data, optional)[0] != 0x20B:
        raise ValueError("not a 64-bit image")
    table = struct.unpack_from("<I", data, optional + 112 + 8)[0]   # data directory 1: imports
    sections = [struct.unpack_from("<IIII", data, optional + optional_size + 40 * i + 8) for i in range(count)]

    def offset(rva):
        for size, address, raw_size, raw in sections:
            if address <= rva < address + max(size, raw_size):
                return rva - address + raw
        raise ValueError(f"address {rva:#x} is outside every section")

    def text(rva):
        start = offset(rva)
        return data[start:data.index(b"\0", start)].decode("ascii")

    found = {}
    entry = offset(table) if table else None
    while entry is not None:
        lookup, _, _, name, address_table = struct.unpack_from("<IIIII", data, entry)
        if not name:
            break
        names = found.setdefault(text(name), [])
        thunk = offset(lookup or address_table)
        while True:
            value = struct.unpack_from("<Q", data, thunk)[0]
            if not value:
                break
            names.append(f"#{value & 0xFFFF}" if value >> 63 else text((value & 0x7FFFFFFF) + 2))
            thunk += 8
        entry += 20
    return found


def problems(found):
    out = []
    for dll, names in found.items():
        if dll.lower() in NOT_IMPORTED:
            out.append(f"{dll} is imported ({', '.join(names)}): call it through Export12 in native/overlay.cpp")
        elif dll.lower() not in ORDINALS_ALLOWED:
            ordinals = [n for n in names if n.startswith("#")]
            if ordinals:
                out.append(f"{dll} is imported by ordinal ({', '.join(ordinals)}): look the function up by name")
    return out


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    found = imports(Path(sys.argv[1]).read_bytes())
    if not found:
        print("no import table found")
        return 1
    bad = problems(found)
    for line in bad:
        print(line)
    if not bad:
        print(f"overlay imports are safe: {len(found)} libraries, none from d3d12.dll, no unexpected ordinal")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
