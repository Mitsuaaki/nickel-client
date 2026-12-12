"""Keep ui/catalog.js in step with native/generated_catalog.hpp.

native/generated_catalog.hpp is the module catalog the overlay runs on (ids, names, descriptions, categories, settings
and defaults). ui/catalog.js is written from it for the launcher and other tools.

  python tools/sync_catalog.py          update the launcher catalogue and generated stamp
  python tools/sync_catalog.py --check  exit 1 when either output is stale (used by ctest)
"""
import hashlib
import json
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "native" / "generated_catalog.hpp"
OUTPUT = ROOT / "ui" / "catalog.js"
STAMP = ROOT / "desktop" / "CatalogStamp.g.cs"
CATEGORIES = ["Combat", "Movement", "Player", "Visuals", "Utility", "HUD", "Other"]
SETTING = ["id", "name", "description", "kind", "minimum", "maximum", "step", "number", "text", "options", "unit",
           "dependsOn", "dependsEqual", "dependsValue"]


def tokens(text):
    """Tokens of a C++ brace initializer: '{', '}', strings, numbers, true/false (commas are separators)."""
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c in " \t\r\n,":
            i += 1
        elif c in "{}":
            yield c
            i += 1
        elif c == '"':
            raw = bytearray()
            i += 1
            while text[i] != '"':
                if text[i] == "\\":
                    nxt = text[i + 1]
                    if nxt in "01234567":
                        j = i + 1
                        while j < i + 4 and text[j] in "01234567":
                            j += 1
                        raw.append(int(text[i + 1:j], 8))
                        i = j
                        continue
                    raw += {"n": b"\n", "t": b"\t", '"': b'"', "\\": b"\\"}.get(nxt, nxt.encode())
                    i += 2
                    continue
                raw += text[i].encode("utf-8")
                i += 1
            i += 1
            yield ("str", raw.decode("utf-8"))
        else:
            j = i
            while j < n and text[j] not in " \t\r\n,{}":
                j += 1
            word = text[i:j]
            i = j
            yield ("bool", word == "true") if word in ("true", "false") else ("num", float(word))


def parse(tok):
    """Nested lists from tokens starting after an opening '{'."""
    out = []
    for t in tok:
        if t == "{":
            out.append(parse(tok))
        elif t == "}":
            return out
        else:
            out.append(t[1])
    return out


def read_header():
    text = HEADER.read_text(encoding="utf-8")
    start = text.index("modules = {") + len("modules = {")
    end = text.index("};", start)
    entries = parse(tokens(text[start:end] + "}"))
    modules = []
    for entry in entries:
        mid, name, description, category, settings = entry
        rows = []
        for s in settings:
            if len(s) != len(SETTING):
                raise ValueError(f"{mid}.{s[0]}: expected {len(SETTING)} setting fields, got {len(s)}")
            row = dict(zip(SETTING, s))
            for key in ("minimum", "maximum", "step", "number"):
                row[key] = row[key] if row[key] != int(row[key]) else int(row[key])
            for key in ("dependsOn", "dependsValue"):
                if row[key] != int(row[key]):
                    raise ValueError(f"{mid}.{row['id']}: {key} must be an integer")
                row[key] = int(row[key])
            rows.append(row)
        modules.append({"id": mid, "name": name, "description": description, "category": category, "settings": rows})
    return modules


def render(modules):
    used = [c for c in CATEGORIES if any(m["category"] == c for m in modules)]
    body = json.dumps({"version": 2, "source": "native/generated_catalog.hpp", "categories": used, "modules": modules},
                      ensure_ascii=False, indent=1)
    return "// Generated from native/generated_catalog.hpp by tools/sync_catalog.py. Do not edit by hand.\n" \
           f"window.NICKEL_CATALOG = {body};\n"


def validate(modules):
    """Reject ambiguous IDs, unreachable controls and invalid defaults before writing either output."""
    if not modules:
        raise ValueError("empty module catalogue")
    known = set()
    for module in modules:
        mid = module["id"]
        if not re.fullmatch(r"[a-z0-9_]+", mid) or mid in known:
            raise ValueError(f"{mid}: invalid or duplicate module id")
        known.add(mid)
        if module["category"] not in CATEGORIES:
            raise ValueError(f"{mid}: unknown category")
        ids = set()
        for index, row in enumerate(module["settings"]):
            sid, kind = row["id"], row["kind"]
            name = f"{mid}.{sid}"
            if not re.fullmatch(r"[a-z0-9_]+", sid) or sid in ids:
                raise ValueError(f"{name}: invalid or duplicate setting id")
            ids.add(sid)
            if kind not in {"bool", "number", "range", "enum", "color", "gradient", "list", "key", "text", "pattern"}:
                raise ValueError(f"{name}: unsupported setting kind {kind}")
            options = row["options"]
            if len(set(options)) != len(options):
                raise ValueError(f"{name}: duplicate choice")
            if kind == "enum" and row["text"] not in options:
                raise ValueError(f"{name}: invalid default choice")
            if kind == "list" and options and any(v not in options for v in row["text"].split(",") if v):
                raise ValueError(f"{name}: unknown default list entry")
            if kind == "bool" and row["number"] not in (0, 1):
                raise ValueError(f"{name}: invalid boolean")
            if kind in {"number", "range"}:
                low, high, value, step = (row[k] for k in ("minimum", "maximum", "number", "step"))
                upper = float(row["text"]) if kind == "range" else value
                if not all(map(math.isfinite, (low, high, value, upper, step))) or not (low <= value <= upper <= high and step > 0):
                    raise ValueError(f"{name}: invalid slider bounds, step or default")
            parent = row["dependsOn"]
            if parent == -1:
                continue
            if not 0 <= parent < index:
                raise ValueError(f"{name}: visibility must reference an earlier control")
            target = module["settings"][parent]
            count = {"bool": 2, "enum": len(target["options"])}.get(target["kind"], 0)
            if not 0 <= row["dependsValue"] < count:
                raise ValueError(f"{name}: invalid visibility choice for {target['id']}")


def stamp(modules, script):
    digest = hashlib.sha256(script.encode("utf-8")).hexdigest().upper()
    return f"""// Generated by tools/sync_catalog.py. Do not edit by hand.
namespace Nickel.Desktop;
internal static class CatalogStamp
{{
    public const int Modules = {len(modules)};
    public const int Settings = {sum(len(m["settings"]) for m in modules)};
    public const string Sha256 = "{digest}";
}}
"""


def main():
    try:
        modules = read_header()
        validate(modules)
    except ValueError as error:
        print(f"Invalid catalogue: {error}", file=sys.stderr)
        return 1
    script = render(modules)
    check = "--check" in sys.argv
    stale = False
    for path, content in ((OUTPUT, script), (STAMP, stamp(modules, script))):
        if path.exists() and path.read_text(encoding="utf-8") == content:
            continue
        if check:
            stale = True
            print(f"{path.relative_to(ROOT)} is stale: run python tools/sync_catalog.py")
        else:
            path.write_text(content, encoding="utf-8", newline="\n")
    if stale:
        return 1
    settings = sum(len(m["settings"]) for m in modules)
    print(f"catalogs in step: {len(modules)} modules, {settings} settings")
    return 0


if __name__ == "__main__":
    sys.exit(main())
