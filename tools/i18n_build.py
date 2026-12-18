"""Builds the language tables the overlay and the launcher read (i18n/out/<code>.bin) from the translations.

  python tools/i18n_build.py            rewrite i18n/<code>.json (merged from i18n/work when present) and i18n/out
  python tools/i18n_build.py --check    exit 1 when a table is out of date (used by ctest)

i18n/<code>.json maps an English text of i18n/source.json to its translation (texts equal to the English one are
left out); i18n/extra.json ({code: {english: translation}}) holds the few texts translated by hand and wins.
A table is UTF-8 records "english\x1Ftranslation\x1E".
Arabic is joined here (letters replaced by their presentation forms, reading order kept): the menu draws glyphs one
by one and cannot join letters itself. Needs `pip install arabic-reshaper` for that language only.
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
I18N = ROOT / "i18n"
LANGS = ["es", "fr", "zh", "ja", "pt", "it", "de", "pl", "ru", "tr", "ar"]     # order = native/lang.hpp, after English


def source():
    data = json.loads((I18N / "source.json").read_text(encoding="utf-8"))
    return data["launcher"] + data["menu"] + data["catalog"]


def merge(code, texts):
    """i18n/work/<code>/part-NN.json (arrays in the order of i18n/work/src) -> dict, when the work files exist."""
    work, src = I18N / "work" / code, I18N / "work" / "src"
    if not work.is_dir():
        return None
    out = {}
    for part in sorted(src.glob("part-*.json")):
        english = json.loads(part.read_text(encoding="utf-8"))
        done = work / part.name
        if not done.exists():
            continue
        translated = json.loads(done.read_text(encoding="utf-8"))
        if len(translated) != len(english):
            raise SystemExit(f"{code}/{part.name}: {len(translated)} translations for {len(english)} texts")
        for a, b in zip(english, translated):
            if isinstance(b, str) and b.strip() and b != a and a.count("{") == b.count("{"):
                out[a] = b
    return {k: out[k] for k in texts if k in out}


def module_names():
    """Module names stay in English everywhere, so a text equal to one (the option "Speed") is not translated."""
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import sync_catalog
    return {m["name"] for m in sync_catalog.read_header()}


def table(code, entries):
    names = module_names()
    entries = {k: v for k, v in entries.items() if k not in names}
    if code == "ar":
        try:
            import arabic_reshaper
        except ImportError:
            return None
        shaper = arabic_reshaper.ArabicReshaper({"delete_harakat": True, "support_ligatures": True})
        entries = {k: shaper.reshape(v) for k, v in entries.items()}
    blob = bytearray()
    for english, translated in entries.items():
        if "\x1e" in english + translated or "\x1f" in english + translated:
            continue
        blob += english.encode("utf-8") + b"\x1f" + translated.encode("utf-8") + b"\x1e"
    return bytes(blob)


def main():
    check = "--check" in sys.argv
    texts = source()
    (I18N / "out").mkdir(exist_ok=True)
    extra = json.loads((I18N / "extra.json").read_text(encoding="utf-8")) if (I18N / "extra.json").exists() else {}
    stale = []
    for code in LANGS:
        path = I18N / f"{code}.json"
        merged = None if check else merge(code, texts)
        if merged is not None:
            path.write_text(json.dumps(merged, ensure_ascii=False, indent=0) + "\n", encoding="utf-8", newline="\n")
        entries = json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}
        entries = {**entries, **extra.get(code, {})}
        blob = table(code, entries)
        if blob is None:
            raise SystemExit("Arabic table unavailable. Install arabic-reshaper==3.1.0 before running checks.")
        out = I18N / "out" / f"{code}.bin"
        if check:
            if not out.exists() or out.read_bytes() != blob:
                stale.append(code)
            continue
        out.write_bytes(blob)
        print(f"{code}: {len(entries)} of {len(texts)} texts, {len(blob)} bytes")
    if check and not stale:
        print("Language tables verified: " + ", ".join(LANGS))
    if stale:
        print("out of date: " + ", ".join(stale) + " (run python tools/i18n_build.py)")
        sys.exit(1)


if __name__ == "__main__":
    main()
