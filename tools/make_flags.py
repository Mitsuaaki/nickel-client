"""Draws the language flags (branding/nickel/flags/<code>.png, 96x64).

  python tools/make_flags.py

The flags are simplified drawings made here (no outside artwork): Spain and Portugal without their arms, Saudi
Arabia with a plain sword and a band standing for the script. The menu draws the same flags itself
(native/menu_flags.hpp); the launcher and the site use these files.
"""
import math
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "branding" / "nickel" / "flags"
LANGS = ["en", "es", "fr", "zh", "ja", "pt", "it", "de", "pl", "ru", "tr", "ar"]
W, H, K = 96, 64, 4          # final size and supersampling


def star(d, cx, cy, r, color, rot=-90.0):
    pts = []
    for i in range(10):
        a = math.radians(rot + i * 36)
        rr = r if i % 2 == 0 else r * 0.382
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    d.polygon(pts, fill=color)


def bands(d, colors, vertical=False, weights=None):
    w, h = W * K, H * K
    weights = weights or [1] * len(colors)
    total, at = sum(weights), 0
    for color, weight in zip(colors, weights):
        nxt = at + weight
        if vertical:
            d.rectangle([w * at / total, 0, w * nxt / total, h], fill=color)
        else:
            d.rectangle([0, h * at / total, w, h * nxt / total], fill=color)
        at = nxt


def flag(code):
    w, h = W * K, H * K
    im = Image.new("RGB", (w, h), "white")
    d = ImageDraw.Draw(im)
    if code == "en":
        d.rectangle([0, 0, w, h], fill="#012169")
        for a, b in (((0, 0), (w, h)), ((0, h), (w, 0))):
            d.line([a, b], fill="white", width=int(h * .2))
        for a, b in (((0, 0), (w, h)), ((0, h), (w, 0))):
            d.line([a, b], fill="#C8102E", width=int(h * .07))
        d.rectangle([w / 2 - h * .17, 0, w / 2 + h * .17, h], fill="white")
        d.rectangle([0, h / 2 - h * .17, w, h / 2 + h * .17], fill="white")
        d.rectangle([w / 2 - h * .1, 0, w / 2 + h * .1, h], fill="#C8102E")
        d.rectangle([0, h / 2 - h * .1, w, h / 2 + h * .1], fill="#C8102E")
    elif code == "es":
        bands(d, ["#AA151B", "#F1BF00", "#AA151B"], weights=[1, 2, 1])
    elif code == "fr":
        bands(d, ["#0055A4", "#FFFFFF", "#EF4135"], vertical=True)
    elif code == "it":
        bands(d, ["#009246", "#FFFFFF", "#CE2B37"], vertical=True)
    elif code == "de":
        bands(d, ["#000000", "#DD0000", "#FFCE00"])
    elif code == "pl":
        bands(d, ["#FFFFFF", "#DC143C"])
    elif code == "ru":
        bands(d, ["#FFFFFF", "#0039A6", "#D52B1E"])
    elif code == "zh":
        d.rectangle([0, 0, w, h], fill="#DE2910")
        u = h / 20
        star(d, 5 * u, 5 * u, 3 * u, "#FFDE00")
        for x, y in ((10, 2), (12, 4), (12, 7), (10, 9)):
            star(d, x * u, y * u, u, "#FFDE00", math.degrees(math.atan2(5 - y, 5 - x)))
    elif code == "ja":
        d.ellipse([w / 2 - h * .3, h * .2, w / 2 + h * .3, h * .8], fill="#BC002D")
    elif code == "pt":
        bands(d, ["#046A38", "#DA291C"], vertical=True, weights=[2, 3])
        cx, r = w * .4, h * .25
        d.ellipse([cx - r, h / 2 - r, cx + r, h / 2 + r], fill="#FFE900")
        r2 = r * .55
        d.rounded_rectangle([cx - r2, h / 2 - r2, cx + r2, h / 2 + r2 * 1.15], radius=r2 * .5, fill="#DA291C",
                            outline="white", width=int(K * 1.5))
    elif code == "tr":
        d.rectangle([0, 0, w, h], fill="#E30A17")
        cx, r = w * .36, h * .25
        d.ellipse([cx - r, h / 2 - r, cx + r, h / 2 + r], fill="white")
        r2 = r * .8
        d.ellipse([cx + r * .25 - r2, h / 2 - r2, cx + r * .25 + r2, h / 2 + r2], fill="#E30A17")
        star(d, cx + r * 1.2, h / 2, r * .5, "white", 180)
    elif code == "ar":
        d.rectangle([0, 0, w, h], fill="#006C35")
        d.rounded_rectangle([w * .2, h * .3, w * .8, h * .48], radius=h * .05, fill="white")
        for x in (.3, .42, .54, .66):
            d.rectangle([w * x, h * .22, w * (x + .035), h * .5], fill="white")
        d.rounded_rectangle([w * .24, h * .64, w * .76, h * .69], radius=h * .02, fill="white")
        d.rectangle([w * .68, h * .59, w * .705, h * .74], fill="white")
    return im.resize((W, H), Image.LANCZOS)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for code in LANGS:
        flag(code).save(OUT / f"{code}.png")
    print(f"{len(LANGS)} flags in {OUT}")


if __name__ == "__main__":
    main()
