"""Check the menu, launcher and localized help against the shipped inputs."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from sync_catalog import read_header


def text(path):
    return (ROOT / path).read_text(encoding="utf-8-sig")


def themes(path):
    result = []
    for line in text(path).splitlines():
        name = re.search(r'"([^"]+)",\s*(\d),', line)
        if name:
            colors = re.findall(r'(?:#|0x)([0-9a-fA-F]{6})', line)
            if colors:
                assert len(colors) == 6, line
                result.append((*name.groups(), *[c.upper() for c in colors]))
    return result


native = themes("native/theme.hpp")
assert native and native == themes("desktop/Theme.cs"), "Launcher and overlay themes differ"
modules = read_header()
refs = {m["id"]: {s["id"] for s in m["settings"]} for m in modules}
assert len(refs) == len(modules)
for module in modules:
    assert len(refs[module["id"]]) == len(module["settings"]), module["id"]
    for i, setting in enumerate(module["settings"]):
        assert -1 <= setting["dependsOn"] < i, setting
        if setting["kind"] == "number":
            assert setting["minimum"] <= setting["number"] <= setting["maximum"] and setting["step"] > 0, setting
        if setting["kind"] == "enum":
            assert setting["text"] in setting["options"], setting

help_text = text("native/catalog/panel_help.hpp")
french = {row.split("\x1f", 1)[0] for row in text("i18n/out/fr.bin").split("\x1e") if row}
hints = re.findall(r'\{"(\w+)", "([^"]+)"\}', help_text)
sections = re.findall(r'\{"(\w+)", "(\w+)", "([^"]+)"\}', help_text)
assert hints and len(set(k for k, _ in hints)) == len(hints)
assert sections and len(set((k, f) for k, f, _ in sections)) == len(sections)
for key, label in hints:
    assert key in refs and label in french, (key, label)
for key, field, label in sections:
    assert field in refs[key], (key, field)
    assert label in french or label in {m["name"] for m in modules}, label
print(f"{len(native)} themes, {len(modules)} modules, {len(hints)} hints and {len(sections)} section labels checked")
