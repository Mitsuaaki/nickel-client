"""Lists the English texts the overlay can show, for translation (i18n/source.json).

  python tools/i18n_extract.py           rewrite i18n/source.json
  python tools/i18n_extract.py --stats   counts only

Two sources:
- the module catalog (native/generated_catalog.hpp): descriptions, setting names and descriptions, options, units,
  categories. Module names are kept in English and are not listed.
- string literals of the menu sources that look like text shown to the player;
- the same for the launcher (desktop/*.cs), which reads the same tables (desktop/Lang.cs).

The overlay translates a text at the moment it is drawn, by looking the English text up (native/lang.hpp), so a
text missing here simply stays in English.
"""
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sync_catalog  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "i18n" / "source.json"
UI_FILES = ["native/menu.cpp", "native/menu_*.hpp", "native/runtime/*.hpp", "native/public_ui.hpp", "native/script_ui.hpp",
            "native/public_page.hpp", "native/theme.hpp", "native/world_seed_rules.hpp"]


EXTRA = ["theme", "change", "modules", "module", "enabled"]      # shown texts the filter below takes for identifiers


def literals(text):
    """Narrow string literals of C++ source, comments and character literals skipped."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if c == "/" and text[i + 1:i + 2] == "/":
            i = text.find("\n", i)
            i = n if i < 0 else i
        elif c == "/" and text[i + 1:i + 2] == "*":
            i = text.find("*/", i) + 2
        elif c == "'":
            i += 2 if text[i + 1] != "\\" else 3
            while i < n and text[i] != "'":
                i += 1
            i += 1
        elif c == '"':
            wide = i > 0 and text[i - 1] in "LuU8R"
            raw = bytearray()
            i += 1
            while text[i] != '"':
                if text[i] == "\\":
                    nxt = text[i + 1]
                    if nxt in "01234567":
                        j = i + 1
                        while j < i + 4 and text[j] in "01234567":
                            j += 1
                        raw.append(int(text[i + 1:j], 8) & 255)
                        i = j
                        continue
                    if nxt == "x":
                        j = i + 2
                        while text[j] in "0123456789abcdefABCDEF":
                            j += 1
                        raw.append(int(text[i + 2:j], 16) & 255)
                        i = j
                        continue
                    raw += {"n": b"\n", "t": b"\t", '"': b'"', "\\": b"\\"}.get(nxt, nxt.encode())
                    i += 2
                    continue
                raw += text[i].encode("utf-8")
                i += 1
            i += 1
            if not wide:
                out.append(raw.decode("utf-8", "replace"))
        else:
            i += 1
    return out


def shown(text):
    """True when a literal reads like text for the player rather than an identifier, a path or a format."""
    if len(text) < 2 or len(text) > 400 or "�" in text or "\n" in text:
        return False
    if not re.search(r"[A-Za-z]{2}", text):
        return False
    if re.search(r"%[-0-9.+ ]*[a-zA-Z]|::|\\|\.(hpp|cpp|json|ini|png|luau|txt|dll|exe)\b|0x[0-9a-f]|https?:|##|^[#./@]", text):
        return False
    if re.fullmatch(r"[a-z0-9_.\-:/]+", text):          # identifiers: aim_assist, hud.x
        return False
    if re.fullmatch(r"[A-Za-z]+[A-Z][a-z]+[A-Za-z]*", text) and " " not in text:   # CamelCase names
        return False
    return True


def catalog_texts(modules):
    seen, out = set(), []

    def add(text):
        text = text.strip() if text else ""
        if text and re.search(r"[A-Za-z]{2}", text) and text not in seen:
            seen.add(text)
            out.append(text)
    for m in modules:
        add(m["category"])
        add(m["description"])
        for s in m["settings"]:
            add(s["name"])
            add(s["description"])
            for o in s["options"]:
                add(o)
            add(s["unit"])
            if s["kind"] == "enum":
                add(s["text"])
    return out


def main():
    modules = sync_catalog.read_header()
    names = {m["name"] for m in modules}
    cat = catalog_texts(modules)
    known = set(cat)
    ui = []
    for pattern in UI_FILES:
        for path in sorted(ROOT.glob(pattern)):
            for text in literals(path.read_text(encoding="utf-8", errors="replace")):
                if text not in known and text not in names and shown(text):
                    known.add(text)
                    ui.append(text)
    launcher = []
    for path in sorted((ROOT / "desktop").glob("*.cs")):
        if path.name in ("GameBuilds.cs", "ReleaseTrust.cs", "Updater.cs", "NativeLoader.cs", "MinecraftConnection.cs"):
            continue          # self-checks and loader errors: English only
        for text in literals(path.read_text(encoding="utf-8", errors="replace")):
            if text not in known and shown(text):
                known.add(text)
                launcher.append(text)
    for text in EXTRA:
        if text not in known:
            known.add(text)
            launcher.append(text)
    ui = [t for t in ui if t == t.strip()]
    launcher = [t for t in launcher if t == t.strip()]
    print(f"catalog: {len(cat)} texts, {sum(map(len, cat))} characters")
    print(f"launcher: {len(launcher)} texts, {sum(map(len, launcher))} characters")
    print(f"menu: {len(ui)} texts, {sum(map(len, ui))} characters")
    if "--stats" in sys.argv:
        return
    OUTPUT.parent.mkdir(exist_ok=True)
    OUTPUT.write_text(json.dumps({"catalog": cat, "menu": ui, "launcher": launcher}, ensure_ascii=False, indent=1) + "\n",
                      encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
