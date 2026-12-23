#!/usr/bin/env python3
"""The instrument emblems of the browser: one logo-like mark per instrument.

Every emblem is drawn here on a 68 x 40 field (the browser's small picture, 1.7 : 1) as a few SVG paths, and written to
native/app/devices/emblems.inc, which devices/emblems.cpp draws. Run after changing a mark:

    python3 tools/native-app/make_emblems.py            # writes emblems.inc
    python3 tools/native-app/make_emblems.py --sheet F  # also F.html, a sheet of all marks to look at

The look (Ilja, 23 Dec 2026: "more professional, like real VSTs", in the direction of Quasar): a nearly black tile
with a glow in the instrument's own colour, and on it a fine mark in a light that runs from white into that colour.

A layer is (style, path): style "F" fills, "S3" strokes 3 wide, "G" is a soft glow that fills the path's box and fades
out to its edge; "a" = the emblem's accent colour, "k" = the tile's own dark (a cut-out), "h" = the plain hue,
"@.5" = half see-through. Without a letter the mark is the light ink.
"""
import math, os, sys

def circ(x, y, r):
    return f"M{x-r:g} {y:g}a{r:g} {r:g} 0 1 0 {2*r:g} 0a{r:g} {r:g} 0 1 0 {-2*r:g} 0Z"

def ell(x, y, rx, ry, rot=0):
    c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    x0, y0, x1, y1 = x - rx * c, y - rx * s, x + rx * c, y + rx * s
    return f"M{x0:.2f} {y0:.2f}A{rx:g} {ry:g} {rot:g} 1 0 {x1:.2f} {y1:.2f}A{rx:g} {ry:g} {rot:g} 1 0 {x0:.2f} {y0:.2f}Z"

def rrect(x, y, w, h, r):
    return (f"M{x+r:g} {y:g}h{w-2*r:g}a{r:g} {r:g} 0 0 1 {r:g} {r:g}v{h-2*r:g}a{r:g} {r:g} 0 0 1 {-r:g} {r:g}"
            f"h{-(w-2*r):g}a{r:g} {r:g} 0 0 1 {-r:g} {-r:g}v{-(h-2*r):g}a{r:g} {r:g} 0 0 1 {r:g} {-r:g}Z")

def star4(x, y, r, w=0.16):
    k = r * w
    return (f"M{x:g} {y-r:g}C{x+k:g} {y-k*2.4:g} {x+k*2.4:g} {y-k:g} {x+r:g} {y:g}C{x+k*2.4:g} {y+k:g} {x+k:g} {y+k*2.4:g} {x:g} {y+r:g}"
            f"C{x-k:g} {y+k*2.4:g} {x-k*2.4:g} {y+k:g} {x-r:g} {y:g}C{x-k*2.4:g} {y-k:g} {x-k:g} {y-k*2.4:g} {x:g} {y-r:g}Z")

E = []  # (type, name, hue, accent colour, layers)
def emblem(t, name, hue, accent, *layers):
    E.append((t, name, hue, accent, layers))

def glow(a=.5, rx=30, ry=19, x=34, y=22, c="h"):
    return (f"G{c}@{a:g}", ell(x, y, rx, ry))

# ---------------------------------------------------------------------------------------------------- Synths (blues)
emblem("saw", "Saw lead", "#3d7bff", "#ffd166", glow(),
       ("S1.6h@.7", "M14 32L32 14V32L50 14V32"),
       ("S3", "M9 29L29 9V29L49 9V29L59 19"))
emblem("square", "Square lead", "#5468ff", "#7df9ff", glow(),
       ("S3", "M8 28H19V11H33V28H47V11H60"),
       ("Fa", rrect(23, 16.5, 6, 6, 1.2)))
emblem("pad", "Soft pad", "#7a7dff", "#ffc8f0", glow(.4),
       ("F@.22", "M6 32Q34 -8 62 32Z"),
       ("F@.45", "M16 32Q34 5 52 32Z"),
       ("Fa", "M25.5 32Q34 17 42.5 32Z"))
emblem("strings", "Strings", "#3b9bff", "#ffcf7a", glow(),
       ("S2.2", "M21 5Q19 20 21 35M30 5Q28.6 20 30 35M39 5Q40.4 20 39 35M48 5Q50 20 48 35"),
       ("S2.8a", "M9 27L59 12"))
emblem("pluck", "Pluck", "#2ea8ff", "#ffffff", glow(.5, 26, 16, 27, 14),
       ("S1.4h@.7", "M8 30H60"),
       ("S2.8", "M8 30L25 9L60 30"),
       ("Fa", circ(25, 9, 3.6)))
emblem("keys", "Soft keys", "#6f86ff", "#ffd9a0", glow(.4),
       ("F", rrect(11, 7, 10, 26, 1.6) + rrect(23, 7, 10, 26, 1.6) + rrect(35, 7, 10, 26, 1.6) + rrect(47, 7, 10, 26, 1.6)),
       ("Fk", rrect(18.5, 6, 7, 16, 1.2) + rrect(42.5, 6, 7, 16, 1.2)),
       ("Fa", rrect(30.5, 6, 7, 16, 1.2)))
emblem("plant", "Plant", "#2fd08f", "#d6ff7a", glow(.45),
       ("S2.6", "M34 36V17"),
       ("F", "M34 21C23 21 16 15 16 5C27 5 34 12 34 21Z"),
       ("Fa", "M34 27C43 27 52 22 52 12C42 12 34 18 34 27Z"))
emblem("wtab", "Wavetable", "#3f6bff", "#8ff0ff", glow(),
       ("S1.8h@.55", "M16 32C22 24 28 24 34 32S46 40 52 32"),
       ("S2.4@.75", "M12 22.5C19 12.5 26.5 12.5 34 22.5S49 32.5 56 22.5"),
       ("S3a", "M8 13C16.5 1 25.5 1 34 13S51.5 25 60 13"))
emblem("vfm", "Vector FM", "#8566ff", "#7dffd0", glow(),
       ("S2.2h@.8", "M44 9Q28 7 12 14M52 21Q36 18 18 25M40 31Q28 30 12 33"),
       ("F", circ(44, 9, 3.6) + circ(40, 31, 3)),
       ("Ga@.7", circ(52, 21, 10)),
       ("Fa", circ(52, 21, 4.4)))
emblem("fm6", "FM6", "#4d63ff", "#ffb74a", glow(.45),
       ("S1.8h", "M47 20L40.5 31.3H27.5L21 20L27.5 8.7H40.5Z"),
       ("S1.4h@.5", "M21 20H47M27.5 8.7L40.5 31.3M40.5 8.7L27.5 31.3"),
       ("F", circ(47, 20, 3.3) + circ(40.5, 31.3, 3.3) + circ(27.5, 31.3, 3.3) + circ(21, 20, 3.3) + circ(40.5, 8.7, 3.3)),
       ("Ga@.7", circ(27.5, 8.7, 9)),
       ("Fa", circ(27.5, 8.7, 3.9)))
emblem("orb", "Orbit", "#3f6dff", "#ffe08a", glow(.3),
       ("Ga@.6", circ(34, 20, 16)),
       ("S2.2", ell(34, 20, 25, 8, -18)),
       ("Fa", circ(34, 20, 6)),
       ("F", circ(56.5, 11.2, 3.2)))
emblem("bball", "Bounce", "#4a94ff", "#ffe27a", glow(),
       ("S2.6", "M8 33Q16 -5 24 33Q31 8 38 33Q43.5 17 49 33Q52.5 25 56 33"),
       ("Ga@.6", circ(16, 12, 9)),
       ("Fa", circ(16, 12, 4)))
# Ballistic: a faceted dart, lit from above, with its vapour trail
emblem("venom", "Ballistic", "#7c5cff", "#ff4d6d", glow(.55, 32, 17, 36, 20),
       ("Ga@.55", ell(18, 20, 16, 7)),
       ("F", "M11 8L62 20L27 20Z"),
       ("Fh@.75", "M11 32L62 20L27 20Z"),
       ("S1.6a", "M5 20H21"),
       ("S1.4a@.6", "M3 14.5H12M3 25.5H12"))

# ---------------------------------------------------------------------------------------------- Bass & acid (greens)
emblem("sub", "Sub bass", "#1fd08a", "#c8ffe4", glow(),
       ("S5", "M9 20C16 1 27 1 34 20S52 39 59 20"))
emblem("bass", "Square bass", "#3ecf6a", "#d7ff5e", glow(.45),
       ("S2.8", rrect(20, 6, 28, 28, 4)),
       ("Ga@.6", circ(34, 20, 13)),
       ("Fa", rrect(28.5, 14.5, 11, 11, 2)))
emblem("reese", "Reese bass", "#19c9c0", "#baff6b", glow(.45),
       ("S2.6", circ(27, 20, 11) + circ(41, 20, 11)),
       ("Ga@.6", circ(34, 20, 12)),
       ("Fa", "M34 11.5A11 11 0 0 1 34 28.5A11 11 0 0 1 34 11.5Z"))
emblem("acid", "Acid", "#a6e22e", "#f6ffc2", glow(.5),
       ("F", "M34 3C39 12 47 19 47 26A13 12 0 0 1 21 26C21 19 29 12 34 3Z"),
       ("S2.4k", "M27 26.5Q27.5 32 33 32.5"))
emblem("growl", "Growl", "#35c860", "#ffef5a", glow(.45),
       ("F", "M9 6H59L53.5 17L47 8L40.5 17L34 8L27.5 17L21 8L14.5 17Z"),
       ("Fa", "M9 34H59L56 24L50 32L44 23L37.5 32L30.5 23L24 32L18 23L12 28Z"))
emblem("sbass", "Sub", "#16c79a", "#7dffc3", glow(.45),
       ("Ga@.55", ell(14.5, 20, 11, 19)),
       ("Fa", rrect(11.5, 5, 6, 30, 2)),
       ("F", rrect(22, 17, 5.5, 18, 2) + rrect(32, 23, 5.5, 12, 2) + rrect(42, 27, 5.5, 8, 2) + rrect(52, 30.5, 4.5, 4.5, 2)))
emblem("psyb", "Psy Bass", "#00d68f", "#f5ff66", glow(.5),
       ("S2.6", "M34 20a2.5 2.5 0 0 1 5 0a5 5 0 0 1 -10 0a7.5 7.5 0 0 1 15 0a10 10 0 0 1 -20 0a12.5 12.5 0 0 1 25 0"),
       ("Fa", circ(34, 20, 2)))
emblem("crk", "Fractal", "#52d273", "#eaffd0", glow(.5),
       ("F", "M34 4L53 35H15Z"),
       ("Fk", "M24.5 19.5H43.5L34 35ZM29.25 11.75H38.75L34 19.5ZM19.75 27.25H29.25L24.5 35ZM38.75 27.25H48.25L43.5 35Z"))
# Proxima Centauri: the red dwarf with its flare, a planet crossing in front, in Quasar's manner
emblem("acen", "Proxima Centauri", "#ff5a36", "#ffd9a8",
       ("Gh@.75", ell(30, 20, 34, 19)),
       ("Ga@.5", ell(30, 20, 30, 4)),
       ("S1.2a@.8", "M2 20H64"),
       ("Fh", circ(30, 20, 11)),
       ("Ga@.95", circ(27, 17, 11)),
       ("S1.3a@.55", ell(31, 21, 27, 9.5, -14)),
       ("Fk", circ(53, 15.2, 4.4)),
       ("S1.3a", "M49.4 17.6A4.4 4.4 0 0 1 51.3 11.1"))

# ------------------------------------------------------------------------------------- Drums & percussion (reds)
on = ((0, 3), (2, 1), (3, 0))
pads = "".join(rrect(17.5 + 8.5 * i, 3.5 + 8.5 * j, 6.5, 6.5, 1.6) for j in range(4) for i in range(4) if (i, j) not in on)
lit = "".join(rrect(17.5 + 8.5 * i, 3.5 + 8.5 * j, 6.5, 6.5, 1.6) for (i, j) in on)
emblem("drums", "Drum kit", "#ff5a5f", "#ffe066", glow(.45), ("F@.9", pads), ("Fa", lit))
emblem("perc", "Percussion", "#ff7a3d", "#fff1c9", glow(.45),
       ("F", rrect(9, 26, 50, 6, 3)),
       ("S2.6", "M54 5L39.5 16.5"),
       ("Ga@.6", circ(37, 18.5, 10)),
       ("Fa", circ(37, 18.5, 4.6)))
emblem("kick", "Kick designer", "#ff3d7f", "#ffd43b", glow(.4),
       ("S3", circ(34, 20, 14.5)),
       ("S1.6h@.8", circ(34, 20, 9)),
       ("Ga@.7", circ(34, 20, 10)),
       ("Fa", circ(34, 20, 4.2)))
emblem("zsnare", "Snare designer", "#ff6248", "#fff3bf", glow(.45),
       ("S2.8", circ(34, 20, 14.5)),
       ("S2.2a", "M23 20l2.75 -5l5.5 10l5.5 -10l5.5 10l2.75 -5"))
emblem("zclap", "Clap designer", "#ff8a2a", "#fff3bf", glow(.45),
       ("S5", "M17 33L29.5 19M51 33L38.5 19"),
       ("S2.2a", "M34 5V12.5M23 7L26.5 13.5M45 7L41.5 13.5"))
emblem("zhat", "Hat designer", "#ffb52e", "#fff6d0", glow(.45),
       ("S1.6h", "M34 3V37"),
       ("F", "M8 17Q34 3 60 17Z"),
       ("Fh@.8", "M8 22Q34 36 60 22Z"),
       ("Fk", circ(34, 12.5, 1.7)))
emblem("ztom", "Tom designer", "#ff4f8b", "#ffd8a8", glow(.45),
       ("S2.6", "M14 13V27A20 6.5 0 0 0 54 27V13"),
       ("Fa@.9", ell(34, 13, 20, 6.5)),
       ("S2.6", ell(34, 13, 20, 6.5)))
emblem("quasar", "Quasar", "#ff5a2a", "#ffc49a",
       ("Gh@.8", ell(34, 20, 34, 13)),
       ("S1.2a@.6", "M34 1V39"),
       ("Fh@.9", ell(34, 20, 30, 4.4)),
       ("Fa", ell(34, 20, 23, 1.8)),
       ("F", circ(34, 20, 10.6)),
       ("Fk", circ(34, 20, 8.8)))

# ------------------------------------------------------------------------------------------------- Physical (golds)
emblem("rmat", "Resonant Matter", "#e0b24a", "#fff0b8", glow(.45),
       ("Fa@.9", "M34 20L48 12V28L34 36Z"),
       ("Fh@.5", "M34 20L20 12V28L34 36Z"),
       ("S2.2", "M34 4L48 12V28L34 36L20 28V12ZM20 12L34 20L48 12M34 20V36"))
emblem("fila", "Filament", "#ff9a2e", "#fff6d6", glow(.3),
       ("Ga@.5", ell(34, 20, 26, 14)),
       ("S3", "M10 9V31M58 9V31"),
       ("S2.4a", "M10 20H16q3 -17 6 0t6 0t6 0t6 0t6 0t6 0H58"))
emblem("mlth", "Monolith", "#c9a66b", "#ffd88a", glow(.45, 30, 14, 34, 34),
       ("S1.4h", "M5 35H63"),
       ("F", "M26 4H40V35H26Z"),
       ("Fh@.6", "M40 4L46 8V35H40Z"),
       ("Ga@.7", circ(55, 10, 8)),
       ("Fa", circ(55, 10, 2.8)))
g = [(x, y) for y in (8, 20, 32) for x in (16, 34, 52)]
emblem("latt", "Lattice", "#d1ab55", "#ffffff", glow(.45),
       ("S1.5h", "M16 8H52M16 32H52M16 8V32M52 8V32M16 20L34 15L52 20M34 8V15M34 15V32"),
       ("F", "".join(circ(x, y, 2.6) for (x, y) in g if (x, y) != (34, 20))),
       ("Ga@.7", circ(34, 15, 9)),
       ("Fa", circ(34, 15, 4)))
emblem("topo", "Topograph", "#c2c244", "#f2ffb0", glow(.4),
       ("S1.6h@.8", "M34 4C52 4 61 13 59 22C57 33 43 37 29 36C15 35 7 27 9 17C11 9 21 4 34 4Z"),
       ("S2", "M35 11C46 11 52 16 51 21.5C50 28 41 30.5 32 29.5C23 28.5 17 24 18 18C19 13.5 26 11 35 11Z"),
       ("Fa", "M36 17C41 17 43.5 19 43 21.5C42.5 24 38 25 34 24.5C29.5 24 26.5 22 27.5 19.5C28.5 17.5 32 17 36 17Z"))
emblem("pno", "Piano", "#e8c98a", "#fff3d6", glow(.35),
       ("F", "M12 5H38C52 5 58 13 58 20C58 27 50 28 45 30C40 32 40 35 33 35H12Z"),
       ("Fk", rrect(15, 8, 8, 24, 1)),
       ("S1.2a", "M15 12H23M15 16H23M15 20H23M15 24H23M15 28H23"))

# ------------------------------------------------------------------------------------------------- Sampling (cyans)
hs = [6, 14, 24, 30, 18, 26, 12, 20, 8, 4]
emblem("sampler", "Sampler", "#22c1f0", "#ffe066", glow(.45),
       ("F", "".join(rrect(10 + 5 * i, 20 - h / 2, 3, h, 1.5) for i, h in enumerate(hs) if i != 3)),
       ("Fa", rrect(25, 5, 3, 30, 1.5)))
emblem("emit", "Emit", "#3aa0ff", "#9dfff0", glow(.3),
       ("Ga@.8", circ(13, 20, 12)),
       ("Fa", circ(13, 20, 4.8)),
       ("F", circ(26, 15.5, 2.8) + circ(26, 24.5, 2.8)),
       ("F@.8", circ(38, 11, 2.3) + circ(38, 20, 2.3) + circ(38, 29, 2.3)),
       ("F@.55", circ(49, 7, 1.9) + circ(49, 15.7, 1.9) + circ(49, 24.3, 1.9) + circ(49, 33, 1.9)),
       ("F@.35", circ(58, 12, 1.4) + circ(58, 20, 1.4) + circ(58, 28, 1.4)))
emblem("vgrain", "Vector Grain", "#1fd6d0", "#ffffff", glow(.45),
       ("Fh@.8", "".join(rrect(11 + 10 * i, 6 + 10 * j, 5, 5, 1.2) for j in range(3) for i in range(5) if (i + j) % 2 == 0 or i == 4)),
       ("S2.6a", "M16 31L50 10"),
       ("Fa", "M56 6L52.5 16.5L45.5 6.5Z"))

# ---------------------------------------------------------------------------------------------------- Voice (pinks)
emblem("vxsyn", "Sing Synth", "#ff5c9a", "#fff0f6", glow(.3),
       ("Ga@.7", circ(15, 20, 12)),
       ("Fa", circ(15, 20, 4.6)),
       ("S2.8", "M25 12.5Q30.5 20 25 27.5"),
       ("S2.6@.75", "M33.5 8Q42 20 33.5 32"),
       ("S2.4h", "M42 4Q54 20 42 36"))
emblem("vxkit", "Mouth Kit", "#ff4f86", "#ffe3ec", glow(.45),
       ("S2.6", "M22 5H46A8 8 0 0 1 54 13V21A8 8 0 0 1 46 29H31L21 36L23 29H22A8 8 0 0 1 14 21V13A8 8 0 0 1 22 5Z"),
       ("Fa", rrect(22, 14, 4, 10, 1.5) + rrect(36, 11, 4, 13, 1.5)),
       ("F", rrect(29, 17.5, 4, 6.5, 1.5) + rrect(43, 16, 4, 8, 1.5)))
n1, n2, n3 = [(15, 11), (15, 29)], [(34, 7), (34, 20), (34, 33)], [(53, 11), (53, 29)]
links = "".join(f"M{a[0]} {a[1]}L{b[0]} {b[1]}" for a in n1 for b in n2) + "".join(f"M{a[0]} {a[1]}L{b[0]} {b[1]}" for a in n2 for b in n3)
emblem("cortex", "Cortex", "#d05cff", "#ffd6ff", glow(.45),
       ("S1.2h@.8", links),
       ("F", "".join(circ(x, y, 3.1) for (x, y) in n1 + n2 + [n3[1]])),
       ("Ga@.7", circ(53, 11, 9)),
       ("Fa", circ(53, 11, 4.2)))

# ------------------------------------------------------------------------------------------- FX, modular, plug-ins
emblem("sfx", "FX", "#9aa6c0", "#ffd43b", glow(.3),
       ("S3", "M7 33C28 33 42 28 50 13"),
       ("Ga@.7", circ(52, 11, 13)),
       ("Fa", star4(52, 11, 10, 0.2)))
emblem("grid", "Grid", "#a070ff", "#ffd166", glow(.45),
       ("S2.6", "M15 11C15 42 53 42 53 11"),
       ("S2.6a", "M28 11C28 27 41 27 41 11"),
       ("F", circ(15, 10, 4.2) + circ(53, 10, 4.2)),
       ("Fa", circ(28, 10, 3.6) + circ(41, 10, 3.6)))
emblem("vst3", "VST3 plug-in", "#8a96ae", "#dbe4f5", glow(.3),
       ("S2.8", "M28 5V13M40 5V13M34 30V37"),
       ("F", "M22 12H46V19A12 12 0 0 1 22 19Z"))


def style(st):
    kind, rest = st[0], st[1:]
    col, alpha, w = 0, 1.0, 0.0
    if "@" in rest:
        rest, a = rest.split("@")
        alpha = float(a)
    if rest[-1:] in ("a", "k", "h"): col, rest = "akh".index(rest[-1]) + 1, rest[:-1]
    if kind == "S": w = float(rest)
    if kind == "G": w = -1.0
    return kind, w, col, alpha

def write_inc(path):
    out = ["// made by tools/native-app/make_emblems.py: do not edit by hand (change the marks there and run it)",
           "// EMBLEM(type, hue, accent colour)  then its layers: LAYER(stroke width, 0 = fill, -1 = glow; colour 0 ink 1 accent 2 cut 3 hue; alpha; path)"]
    for t, name, hue, acc, layers in E:
        out.append(f'EMBLEM("{t}", 0xff{hue[1:]}, 0xff{acc[1:]})  // {name}')
        for st, d in layers:
            k, w, col, al = style(st)
            out.append(f'LAYER({float(w)!r}f, {col}, {float(al)!r}f, "{d}")')
    open(path, "w").write("\n".join(out) + "\n")

def shade(hexc, f):
    r, g, b = (int(hexc[i:i + 2], 16) for i in (1, 3, 5))
    m = (lambda v: round(v * f)) if f <= 1 else (lambda v: round(v + (255 - v) * (f - 1)))
    return "#%02x%02x%02x" % (m(r), m(g), m(b))

# the tile and the ink, the same numbers as devices/emblems.cpp
TOP, BOTTOM, CUT, INK0, INK1 = 0.20, 0.07, 0.09, 1.92, 1.30

def svg(e, w, uid):
    t, name, hue, acc, layers = e
    s = [f'<svg width="{w}" height="{w*40/68:g}" viewBox="0 0 68 40"><defs>'
         f'<linearGradient id="g{uid}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{shade(hue,TOP)}"/><stop offset="1" stop-color="{shade(hue,BOTTOM)}"/></linearGradient>'
         f'<linearGradient id="i{uid}" gradientUnits="userSpaceOnUse" x1="0" y1="4" x2="0" y2="36"><stop offset="0" stop-color="{shade(hue,INK0)}"/><stop offset="1" stop-color="{shade(hue,INK1)}"/></linearGradient>'
         f'<clipPath id="c{uid}"><rect width="68" height="40" rx="5"/></clipPath>']
    body = [f'<g clip-path="url(#c{uid})"><rect width="68" height="40" fill="url(#g{uid})"/>']
    for n, (st, d) in enumerate(layers):
        k, lw, col, al = style(st)
        c = [f"url(#i{uid})", acc, shade(hue, CUT), hue][col]
        if k == "G":
            s.append(f'<radialGradient id="r{uid}_{n}"><stop offset="0" stop-color="{c}" stop-opacity="{al}"/><stop offset="1" stop-color="{c}" stop-opacity="0"/></radialGradient>')
            body.append(f'<path d="{d}" fill="url(#r{uid}_{n})"/>')
        elif k == "F": body.append(f'<path d="{d}" fill="{c}" fill-opacity="{al}"/>')
        else: body.append(f'<path d="{d}" fill="none" stroke="{c}" stroke-opacity="{al}" stroke-width="{lw}" stroke-linecap="round" stroke-linejoin="round"/>')
    body.append('<rect x=".5" y=".5" width="67" height="39" rx="4.5" fill="none" stroke="#fff" stroke-opacity=".09"/></g></svg>')
    return "".join(s) + "</defs>" + "".join(body)

def sheet(path):
    h = ['<html><body style="margin:0;background:#15161a;color:#e8eaf0;font:15px Inter,Helvetica,Arial,sans-serif"><div style="padding:24px;width:1500px">',
         '<div style="display:grid;grid-template-columns:repeat(6,1fr);gap:18px 14px">']
    for i, e in enumerate(E):
        h.append(f'<div>{svg(e, 204, "a%d" % i)}<div style="display:flex;align-items:center;gap:9px;margin-top:8px">{svg(e, 51, "b%d" % i)}<span>{e[1]}</span></div></div>')
    h.append("</div></div></body></html>")
    open(path + ".html", "w").write("".join(h))

if __name__ == "__main__":
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    write_inc(os.path.join(root, "native/app/devices/emblems.inc"))
    if "--sheet" in sys.argv: sheet(sys.argv[sys.argv.index("--sheet") + 1])
    print(len(E), "emblems")
