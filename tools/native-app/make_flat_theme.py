#!/usr/bin/env python3
"""Writes themes/flat.tokens.json, the theme of the flat design language (docs/native-ui/design-language.md).

Every colour is computed from five choices, so a change of mind is one argument and not sixty hand-typed values.
The defaults are Ilja's picks of 24 December 2026 (TO2 TI1 AC0 CC3 CO1 on the review page):

  --tone     1 soft, 2 medium (default), 3 strong             how dark the greys are and how bright the text is
  --tint     1 neutral (default), 2 cool, 3 warm              the faint colour inside the greys
  --accent   0 the blue of Orbit night (default), 1 calm blue, 2 amber, 3 teal, 4 no colour
  --clips    1 quiet, 2 medium, 3 vivid as now (default)      how much colour the track colours and clips carry
  --corners  1 sharp (default), 2 soft, 3 round               the corner scale

  python3 tools/native-app/make_flat_theme.py           writes the file
  python3 tools/native-app/make_flat_theme.py --check   exit 1 when the file in the repository is not what this writes

The colours are made in OKLCH (lightness, strength, hue), where equal lightness looks equally light for every hue.
With --clips 1 or 2 that puts all track colours into one band; --clips 3 keeps the song's own colours.
"""
import argparse
import json
import math
import os
import sys

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "themes", "flat.tokens.json")

# lightness of each grey step (0 = black, 1 = white)
TONE = {
    1: dict(well=0.2, ground=0.235, panel=0.272, raised=0.318, hover=0.352, press=0.388, line=0.335, line2=0.41, ink=0.895, lab=0.735, mut=0.615, dis=0.5),
    2: dict(well=0.168, ground=0.202, panel=0.238, raised=0.285, hover=0.32, press=0.356, line=0.3, line2=0.378, ink=0.92, lab=0.745, mut=0.61, dis=0.478),
    3: dict(well=0.138, ground=0.168, panel=0.2, raised=0.25, hover=0.288, press=0.325, line=0.262, line2=0.345, ink=0.948, lab=0.775, mut=0.63, dis=0.47),
}
TINT = {1: (0.003, 260), 2: (0.011, 258), 3: (0.008, 72)}                 # strength, hue
ACCENT = {1: (0.7, 0.125, 256), 2: (0.79, 0.13, 76), 3: (0.76, 0.1, 196), 4: (0.9, 0.0, 0)}
ACCENT_NOW = ("#4c8dff", "#2f6fe6", "#ffffff")                             # accent 0: Orbit night's blue, its fill and the writing on it
BAND = {1: (0.71, 0.082), 2: (0.735, 0.108), 3: (0, 0)}                    # lightness and strength of every track colour; 3 = the song's own vivid colours
BODY = {1: 0.27, 2: 0.4, 3: 0.36}                                          # share of the colour in a clip's body
PAL_NOW = ["#4874C7", "#45AB88", "#CDB107", "#E44165", "#CA8A48", "#A17FFE", "#20C3E5", "#FE73C4"]  # Orbit night's track colours
CORNERS = {1: (1, 3, 1, 4), 2: (3, 6, 3, 8), 3: (4, 10, 4, 13)}            # buttons (a control is this + 1), menus and panels, clips, windows
HEAD = -0.38                                                               # a clip's title bar: the colour 38% darker, so light writing reads on every hue
# the palette's order is Orbit night's: blue, green, yellow, red, orange, violet, teal, pink
HUES = [254, 152, 94, 20, 56, 298, 196, 346]
LIFT = [-0.01, 0.01, 0.05, 0.0, 0.015, -0.01, 0.01, 0.0]                   # yellow needs a little more light to stay yellow


def oklch(L, C, h):
    """OKLCH to #rrggbb; the strength is reduced until the colour fits sRGB."""
    def lin(c):
        a, b = c * math.cos(math.radians(h)), c * math.sin(math.radians(h))
        l = (L + 0.3963377774 * a + 0.2158037573 * b) ** 3
        m = (L - 0.1055613458 * a - 0.0638541728 * b) ** 3
        s = (L - 0.0894841775 * a - 1.291485548 * b) ** 3
        return (4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
                -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
                -0.0041960863 * l - 0.7034186147 * m + 1.707614701 * s)
    c, rgb = C, lin(C)
    for _ in range(40):
        if all(-0.0005 <= v <= 1.0005 for v in rgb):
            break
        c *= 0.95
        rgb = lin(c)
    out = []
    for v in rgb:
        v = min(1.0, max(0.0, v))
        v = 12.92 * v if v <= 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055
        out.append(int(math.floor(min(1.0, max(0.0, v)) * 255 + 0.5)))
    return "#%02x%02x%02x" % tuple(out)


def mix(a, b, t):
    """t = share of b."""
    pa, pb = [int(a[i:i + 2], 16) for i in (1, 3, 5)], [int(b[i:i + 2], 16) for i in (1, 3, 5)]
    return "#%02x%02x%02x" % tuple(int(math.floor(x + (y - x) * t + 0.5)) for x, y in zip(pa, pb))


def build(tone, tint, accent, clips, corners):
    tc, th = TINT[tint]
    g = {k: oklch(v, tc * 0.6 if k in ("ink", "lab", "mut", "dis") else tc, th) for k, v in TONE[tone].items()}
    if accent == 0:
        acc, acc_fill, on_acc = ACCENT_NOW
    else:
        aL, aC, aH = ACCENT[accent]
        acc, acc_fill, on_acc = oklch(aL, aC, aH), oklch(aL - 0.09, aC, aH), oklch(0.17, 0.01, 258)
    rec, ok, warn = oklch(0.66, 0.185, 25), oklch(0.75, 0.125, 156), oklch(0.81, 0.125, 84)
    bL, bC = BAND[clips]
    pal = [oklch(bL + LIFT[i], bC, h) for i, h in enumerate(HUES)] if bL > 0 else [c.lower() for c in PAL_NOW]
    rad, rad_l, rad_clip, rad_w = CORNERS[corners]
    color = {
        # surfaces, from sunk to raised
        "display": g["well"], "bg": g["ground"], "chrome": g["panel"], "panel": g["panel"], "panel2": mix(g["panel"], g["raised"], 0.5),
        "strip": g["raised"], "glass": g["panel"], "line": g["line"], "ruler": g["panel"],
        # writing
        "ink": g["ink"], "lab": g["lab"], "mut": g["mut"], "dis": g["dis"], "rulerTxt": g["lab"],
        # the one accent, and the states with a meaning
        "accent": acc, "onAccent": on_acc, "accentFill": acc_fill, "sel": acc, "unit": g["lab"],
        "rec": rec, "over": rec, "warn": warn, "ok": ok,
        "focusIn": g["line2"], "focusOut": g["well"],
        "tip": g["raised"], "tipInk": g["ink"], "tipEdge": g["line2"],
        # the arrangement
        "lkPage": g["ground"], "lkLane": g["ground"], "lkSel": mix(g["ground"], g["panel"], 0.6), "lkSep": mix(g["ground"], g["line"], 0.55),
        "lkRuler": g["panel"], "lkRulerLine": g["line2"], "lkRulerTxt": g["lab"], "lkHint": g["dis"], "lkPlay": g["ink"], "lkGrid": "#ffffff",
    }
    num = lambda v: {"$type": "number", "$value": str(v)}
    look = {
        "lkGridK": num(0.8), "lkMixA": num(0), "lkClipA": num(BODY[clips]), "lkRadius": num(rad_clip), "lkHead": num(HEAD), "lkDarkInk": num(0),
        "lkCorner": num(rad), "lkCornerL": num(rad_l), "lkCornerW": num(rad_w),
        "lkFader": num(0), "lkSharp": num(0), "lkMeter": {"$type": "string", "$value": "classic"},
        "lkBandL": num(bL), "lkBandC": num(bC), "lkFlat": num(1),
        "lkPal": {"$type": "string", "$value": " ".join(pal)},
    }
    return {
        "$description": "Fortuan flat: the theme of the design language (docs/native-ui/design-language.md). Written by "
                        "tools/native-app/make_flat_theme.py --tone %d --tint %d --accent %d --clips %d --corners %d, never typed by hand" % (tone, tint, accent, clips, corners),
        "color": {k: {"$type": "color", "$value": v} for k, v in color.items()},
        "look": look,
        "$extensions": {"audiolab": {"name": "Fortuan flat", "mode": "dark"}},
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tone", type=int, default=2, choices=[1, 2, 3])
    ap.add_argument("--tint", type=int, default=1, choices=[1, 2, 3])
    ap.add_argument("--accent", type=int, default=0, choices=[0, 1, 2, 3, 4])
    ap.add_argument("--clips", type=int, default=3, choices=[1, 2, 3])
    ap.add_argument("--corners", type=int, default=1, choices=[1, 2, 3])
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--out", default=OUT)
    a = ap.parse_args()
    if a.check:  # with the choices the file itself names, so a file made with other choices still checks
        have = open(a.out).read() if os.path.exists(a.out) else ""
        for k in ("tone", "tint", "accent", "clips", "corners"):
            at = have.find("--%s " % k)
            if at >= 0:
                setattr(a, k, int(have[at + len(k) + 3]))
    text = json.dumps(build(a.tone, a.tint, a.accent, a.clips, a.corners), indent=1) + "\n"
    if a.check:
        if have != text:
            print("themes/flat.tokens.json is not what make_flat_theme.py writes with these choices")
            return 1
        print("themes/flat.tokens.json is up to date")
        return 0
    with open(a.out, "w") as f:
        f.write(text)
    print("wrote", os.path.normpath(a.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
