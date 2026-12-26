#!/usr/bin/env python3
"""The instrument emblems of the browser: one logo-like mark per instrument.

Every emblem is drawn here on a 68 x 40 field (the browser's small picture, 1.7 : 1) as a few SVG paths, and written to
native/app/devices/emblems.inc, which devices/emblems.cpp draws. Run after changing a mark:

    python3 tools/native-app/make_emblems.py            # writes emblems.inc
    python3 tools/native-app/make_emblems.py --sheet F  # also F.html, a sheet of all marks to look at

The look (Ilja, 23 Dec 2026): "more professional, like real VSTs"; "think of each device as if it's a company",
so every instrument is a brand of its own: a bold, constructed mark (one idea, cut-outs instead of thin lines) on
its own plate, most of them nearly black in the brand's colour, some in the solid colour, some warm white. Little
glow (he does not like the glow effect); only Quasar and Proxima Centauri, whose subject is light, keep theirs.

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

E = []  # (type, name, hue, accent colour, layers, plate)
# plate: every instrument is its own brand, so the grounds differ: "dark" = nearly black in the hue with the mark in
# light, "solid" = the brand colour with a white mark, "light" = a warm white with the mark in the dark brand colour
def emblem(t, name, hue, accent, *layers, plate="dark"):
    E.append((t, name, hue, accent, layers, plate))

def glow(a=.5, rx=30, ry=19, x=34, y=22, c="h"):
    return (f"G{c}@{a:g}", ell(x, y, rx, ry))

# ---------------------------------------------------------------------------------------------------- Synths (blues)
emblem("saw", "Saw lead", "#3d7bff", "#ffd166", glow(),
       ("F", circ(34, 20, 16)),
       ("S3.4k", "M21 26L29 14V26L39 14V26L47 16"))
emblem("square", "Square lead", "#4353e0", "#7df9ff", glow(),
       ("F", rrect(18, 4, 32, 32, 7)),
       ("S3.2k", "M18 25H27V15H41V25H50"),
       ("Fa", rrect(31, 17.2, 5.6, 5.6, 1.2)), plate="solid")
emblem("pad", "Soft pad", "#7a7dff", "#ffc8f0", glow(.4),
       ("F@.22", "M6 32Q34 -8 62 32Z"),
       ("F@.45", "M16 32Q34 5 52 32Z"),
       ("Fa", "M25.5 32Q34 17 42.5 32Z"))
emblem("strings", "Strings", "#2a6fd1", "#d98a1e", glow(),
       ("S5", "M19 18V34M29 13V34M39 9V34M49 5V34"),
       ("S3.2k", "M10 30L58 15"),
       ("S1.6a", "M10 30L58 15"), plate="light")
emblem("pluck", "Pluck", "#2ea8ff", "#ffffff", glow(),
       ("F", "M34 37C27 29 19 19 19 12A7 7 0 0 1 26 5H42A7 7 0 0 1 49 12C49 19 41 29 34 37Z"),
       ("S2.6k", "M12 15H56"),
       ("S1.3a", "M8 15H19M49 15H60"))
emblem("keys", "Soft keys", "#6f86ff", "#ffd9a0", glow(.4),
       ("F", rrect(17, 4, 34, 32, 6)),
       ("S1.6k", "M28.3 22V36M39.7 22V36"),
       ("Fk", rrect(24.8, 4, 7, 18, 1.2) + rrect(36.2, 4, 7, 18, 1.2)))
emblem("plant", "Plant", "#15936b", "#d6ff7a", glow(.45),
       ("S3.2", "M34 22V36"),
       ("F", "M33 27C21 27 14 19 14 7C26 7 33 15 33 27Z"),
       ("Fa", "M35 27C47 27 54 19 54 7C42 7 35 15 35 27Z"), plate="solid")
emblem("wtab", "Wavetable", "#3f6bff", "#8ff0ff", glow(),
       ("S4a", "M14 10C20.7 3 27.3 3 34 10S47.3 17 54 10"),
       ("S4@.8", "M14 20C20.7 13 27.3 13 34 20S47.3 27 54 20"),
       ("S4h", "M14 30C20.7 23 27.3 23 34 30S47.3 37 54 30"))
emblem("vfm", "Vector FM", "#8566ff", "#7dffd0", glow(),
       ("S4", "M10 26C15 10 22 10 27 21S39 31 45 14"),
       ("Fa", "M51 3L53.5 19.5L38.5 13Z"),
       ("Fa", circ(10, 26, 3.4)))
emblem("fm6", "FM6", "#4d63ff", "#ffb74a", glow(.45),
       ("F", "M34 3L48.7 11.5V28.5L34 37L19.3 28.5V11.5Z"),
       ("Fk", circ(34, 10.5, 2.6) + circ(42.2, 15.25, 2.6) + circ(42.2, 24.75, 2.6) + circ(34, 29.5, 2.6) + circ(25.8, 24.75, 2.6)),
       ("Fa", circ(25.8, 15.25, 3)),
       ("S1.6k", "M34 10.5L42.2 24.75H25.8Z"))
emblem("orb", "Orbit", "#3f6dff", "#ffe08a", glow(.3),
       ("S3", ell(34, 20, 25, 8, -18)),
       ("Fk", circ(34, 20, 11.5)),
       ("Fa", circ(34, 20, 8.5)),
       ("S3", "M10.22 27.73A25 8 -18 0 0 57.78 12.27"),
       ("F", circ(57, 12, 3)))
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
emblem("sub", "Sub bass", "#0f9d6b", "#c8ffe4", glow(),
       ("S5", "M9 20C16 1 27 1 34 20S52 39 59 20"), plate="solid")
emblem("bass", "Square bass", "#3ecf6a", "#d7ff5e", glow(.45),
       ("S2.8", rrect(20, 6, 28, 28, 4)),
       ("Ga@.6", circ(34, 20, 13)),
       ("Fa", rrect(28.5, 14.5, 11, 11, 2)))
emblem("reese", "Reese bass", "#0e8f8f", "#7ac70c", glow(.45),
       ("S2.6", circ(27, 20, 11) + circ(41, 20, 11)),
       ("Ga@.6", circ(34, 20, 12)),
       ("Fa", "M34 11.5A11 11 0 0 1 34 28.5A11 11 0 0 1 34 11.5Z"), plate="light")
emblem("acid", "Acid", "#a6e22e", "#f6ffc2", glow(.5),
       ("F", "M34 2C40 12 48 19 48 26A14 12.5 0 0 1 20 26C20 19 28 12 34 2Z"),
       ("S2.6k", "M25.5 26l3.4 -5l5.1 9l5.1 -9l3.4 5"))
emblem("growl", "Growl", "#35c860", "#ffef5a", glow(.45),
       ("F", "M9 6H59L53.5 17L47 8L40.5 17L34 8L27.5 17L21 8L14.5 17Z"),
       ("Fa", "M9 34H59L56 24L50 32L44 23L37.5 32L30.5 23L24 32L18 23L12 28Z"))
emblem("sbass", "Sub", "#16c79a", "#7dffc3", glow(.45),
       ("Ga@.55", ell(14.5, 20, 11, 19)),
       ("Fa", rrect(11.5, 5, 6, 30, 2)),
       ("F", rrect(22, 17, 5.5, 18, 2) + rrect(32, 23, 5.5, 12, 2) + rrect(42, 27, 5.5, 8, 2) + rrect(52, 30.5, 4.5, 4.5, 2)))
emblem("psyb", "Psy Bass", "#00875a", "#e0a800", glow(.5),
       ("S2.6", "M34 20a2.5 2.5 0 0 1 5 0a5 5 0 0 1 -10 0a7.5 7.5 0 0 1 15 0a10 10 0 0 1 -20 0a12.5 12.5 0 0 1 25 0"),
       ("Fa", circ(34, 20, 2)), plate="light")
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
emblem("drums", "Drum kit", "#d83a40", "#ffe066", glow(.45), ("F@.9", pads), ("Fa", lit), plate="solid")
emblem("perc", "Percussion", "#ff7a3d", "#fff1c9", glow(.45),
       ("F", rrect(9, 26, 50, 6, 3)),
       ("S2.6", "M54 5L39.5 16.5"),
       ("Ga@.6", circ(37, 18.5, 10)),
       ("Fa", circ(37, 18.5, 4.6)))
emblem("kick", "Kick designer", "#c2255c", "#ffd43b", glow(.4),
       ("S3", circ(34, 20, 14.5)),
       ("S1.6h@.8", circ(34, 20, 9)),
       ("Ga@.7", circ(34, 20, 10)),
       ("Fa", circ(34, 20, 4.2)), plate="solid")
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

# ------------------------------------------------------------------------------------------------- Group G5, the creative instruments
def bird(x, y, s, a=0):   # a bird on the wing, seen from below; a: how far it leans
    p = [(-8, -4 + a), (-3, -6), (0, -.6), (3, -6), (8, -4 - a), (3, -2.6), (0, 3.4), (-3, -2.6)]
    q = [(x + s * u, y + s * v) for u, v in p]
    f = lambda i: f"{q[i][0]:.2f} {q[i][1]:.2f}"
    return f"M{f(0)}Q{f(1)} {f(2)}Q{f(3)} {f(4)}Q{f(5)} {f(6)}Q{f(7)} {f(0)}Z"
emblem("starl", "Starlings", "#5a6fe0", "#ffb68c", glow(.4),
       ("F", bird(27, 17, 1.75, -1) + bird(45, 11, 1.05, 1.4)),
       ("F@.75", bird(12, 11, .72, 1) + bird(56, 21, .8, -1)),
       ("Fa", bird(43, 25, .95, .6)),
       ("S1.6h", "M6 34H62"))
emblem("meldo", "Rosetta", "#b8532a", "#7fd0e8", glow(.4),   # two hands of writing that say one thing
       ("S3.2", "M7 5C19 7 23 16 34 20H62"),
       ("S3.2a", "M7 35C19 33 23 24 34 20"),
       ("Fa", circ(34, 20, 4)))
emblem("etrum", "Electrum", "#b08a24", "#dfe6ee", glow(.4),   # two coins, one gold and one silver, half melted into each other
       ("F", circ(26, 20, 13)),
       ("Fa@.9", circ(43, 20, 13)),
       ("S1.6@.6", circ(26, 20, 9.4)), ("S1.6@.6", circ(43, 20, 9.4)))
emblem("bfly", "Butterfly", "#b8407c", "#ffd3ea", glow(.4),   # the two wings of the weather model
       ("Fa@.35", "M34 27C27 10 9 4 7 14C5 23 20 30 34 27ZM34 27C41 10 59 4 61 14C63 23 48 30 34 27Z"),
       ("S1.7", "M34 27C27 10 9 4 7 14C5 23 20 30 34 27C46 24 57 21 55 14C53 8 41 12 34 27C29 34 18 35 17 30C16 25 27 25 34 27C41 29 50 33 52 28C53 24 42 23 34 27"),
       ("F", "M31.6 27a2.4 2.4 0 1 0 4.8 0a2.4 2.4 0 1 0-4.8 0Z"))
emblem("thrt", "Throat", "#a83c34", "#ffc9b4", glow(.4),   # an open mouth, the tongue in it, and what it says
       ("F@.95", "M8 20C14 8 24 7 29 11C34 7 44 8 50 20C44 34 36 37 29 37C22 37 14 34 8 20ZM14 20C20 26 24 28 29 28C34 28 38 26 44 20C38 15 34 15 29 17C24 15 20 15 14 20Z"),
       ("Fa", "M19 23.4C22 20.6 26 20 29 21.4C32 20 36 20.6 39 23.4C36 26.6 33 28 29 28C25 28 22 26.6 19 23.4Z"),
       ("S1.7@.8", "M54.5 13C57.5 17 57.5 23 54.5 27M59 9C64 15.500 64 24.500 59 31"))
emblem("canvs", "Canvas", "#c8761c", "#ffe9b0", glow(.4),   # a stroke of the brush over the rows, and the line that reads it
       ("S1.2@.35", "M7 13H52M7 20H52M7 27H52M7 34H52"),
       ("S4.5", "M8 31C15 31 16 15 24 15C32 15 31 28 39 27C46 26 47 12 54 11"),
       ("S1.7", "M46 6V38"), ("F", "M54 11a3.2 3.2 0 1 0 6.4 0a3.2 3.2 0 1 0-6.4 0Z"))

# ------------------------------------------------------------------------------------------------- Physical (golds)
emblem("carou", "Carousel", "#a8602a", "#ffd9ae",   # the ring from above, its strings, one arm with its pin
       ("S2.4", "M8 27a26 8.5 0 1 0 52 0a26 8.5 0 1 0-52 0Z"),
       ("S2.6", "M13 23V11M22.5 19.6V5M34 18.5V8.5M45.5 19.6V3M55 23V13"),
       ("S3a", "M34 27L49 31.4"),
       ("Fa", circ(34, 27, 3.4) + circ(50, 31.7, 2.8)))
emblem("rmat", "Resonant Matter", "#e0b24a", "#fff0b8", glow(.45),
       ("Fa@.9", "M34 20L48 12V28L34 36Z"),
       ("Fh@.5", "M34 20L20 12V28L34 36Z"),
       ("S2.2", "M34 4L48 12V28L34 36L20 28V12ZM20 12L34 20L48 12M34 20V36"))
emblem("fila", "Filament", "#ff9a2e", "#fff6d6", glow(.3),
       ("Ga@.5", ell(34, 20, 26, 14)),
       ("S3", "M10 9V31M58 9V31"),
       ("S2.4a", "M10 20H16q3 -17 6 0t6 0t6 0t6 0t6 0t6 0H58"))
emblem("mlth", "Monolith", "#3a3226", "#c98a1e", glow(.45, 30, 14, 34, 34),
       ("S1.4h", "M5 35H63"),
       ("F", "M26 4H40V35H26Z"),
       ("Fh@.6", "M40 4L46 8V35H40Z"),
       ("Ga@.7", circ(55, 10, 8)),
       ("Fa", circ(55, 10, 2.8)), plate="light")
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
emblem("pno", "Piano", "#2b2620", "#b8862e", glow(.35),
       ("F", "M12 5H38C52 5 58 13 58 20C58 27 50 28 45 30C40 32 40 35 33 35H12Z"),
       ("Fk", rrect(15, 8, 8, 24, 1)),
       ("S1.2a", "M15 12H23M15 16H23M15 20H23M15 24H23M15 28H23"), plate="light")

# ------------------------------------------------------------------------------------------------- Sampling (cyans)
hs = [6, 14, 24, 30, 18, 26, 12, 20, 8, 4]
emblem("sampler", "Sampler", "#0e86ad", "#ffe066", glow(.45),
       ("F", "".join(rrect(10 + 5 * i, 20 - h / 2, 3, h, 1.5) for i, h in enumerate(hs) if i != 3)),
       ("Fa", rrect(25, 5, 3, 30, 1.5)), plate="solid")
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
emblem("vxkit", "Mouth Kit", "#c2255c", "#ff7a3d", glow(.45),
       ("S2.6", "M22 5H46A8 8 0 0 1 54 13V21A8 8 0 0 1 46 29H31L21 36L23 29H22A8 8 0 0 1 14 21V13A8 8 0 0 1 22 5Z"),
       ("Fa", rrect(22, 14, 4, 10, 1.5) + rrect(36, 11, 4, 13, 1.5)),
       ("F", rrect(29, 17.5, 4, 6.5, 1.5) + rrect(43, 16, 4, 8, 1.5)), plate="light")
n1, n2, n3 = [(15, 11), (15, 29)], [(34, 7), (34, 20), (34, 33)], [(53, 11), (53, 29)]
links = "".join(f"M{a[0]} {a[1]}L{b[0]} {b[1]}" for a in n1 for b in n2) + "".join(f"M{a[0]} {a[1]}L{b[0]} {b[1]}" for a in n2 for b in n3)
emblem("cortex", "Cortex", "#9b36b7", "#ffd6ff", glow(.45),
       ("S1.2h@.8", links),
       ("F", "".join(circ(x, y, 3.1) for (x, y) in n1 + n2 + [n3[1]])),
       ("Ga@.7", circ(53, 11, 9)),
       ("Fa", circ(53, 11, 4.2)), plate="solid")

# ------------------------------------------------------------------------------------------- FX, modular, plug-ins
emblem("sfx", "FX", "#9aa6c0", "#ffd43b", glow(.3),
       ("S3", "M7 33C28 33 42 28 50 13"),
       ("Ga@.7", circ(52, 11, 13)),
       ("Fa", star4(52, 11, 10, 0.2)))
cell = lambda i, j: rrect(8 + 13.5 * i, 4 + 11.5 * j, 11.5, 9, 2)
emblem("grid", "Grid", "#a070ff", "#ffd166", glow(.45),
       ("S1.3h", "".join(cell(i, j) for j in range(3) for i in range(4))),
       ("F", cell(0, 0) + cell(2, 1)),
       ("Fh@.8", cell(3, 0) + cell(1, 2)),
       ("Fa", cell(3, 2)),
       ("S2.2a", "M13.75 8.5C13.75 27 40.75 2 40.75 20"),
       ("S2.2a", "M40.75 20C40.75 36 54.25 20 54.25 31.5"),
       ("Fk", circ(13.75, 8.5, 1.7) + circ(40.75, 20, 1.7) + circ(54.25, 31.5, 1.7)))
emblem("vst3", "VST3 plug-in", "#8a96ae", "#dbe4f5", glow(.3),
       ("S2.8", "M28 5V13M40 5V13M34 30V37"),
       ("F", "M22 12H46V19A12 12 0 0 1 22 19Z"))


# ------------------------------------------------------------------------------------------------ finer detail
# (Ilja, third round: "more fidelity".) Thin lines and small parts in the hue, so the marks stay clear when small.
def detail(t, *layers, at=1):
    for n, e in enumerate(E):
        if e[0] == t:
            l = list(e[4])
            l[at:at] = layers
            E[n] = e[:4] + (tuple(l),) + e[5:]
            return
    raise KeyError(t)
END = 99
ticks = lambda x, y, r0, r1, n, a0=0: "".join(
    f"M{x + r0 * math.cos(a0 + 2 * math.pi * i / n):.2f} {y + r0 * math.sin(a0 + 2 * math.pi * i / n):.2f}"
    f"L{x + r1 * math.cos(a0 + 2 * math.pi * i / n):.2f} {y + r1 * math.sin(a0 + 2 * math.pi * i / n):.2f}" for i in range(n))
dots = lambda pts, r: "".join(circ(x, y, r) for (x, y) in pts)

detail("pad", ("S1h@.8", "M4 32H64"), ("S1@.5", "M6 32Q34 -8 62 32M16 32Q34 5 52 32"), at=END)
detail("venom", ("S1@.9", "M11 8L62 20"), ("S1k@.5", "M27 20H62"), at=END)
t3 = lambda x, y, w: f"M{x:g} {y:g}h{w:g}l{-w / 2:g} {w * 31 / 38:.3f}Z"  # a small triangle, point down
detail("crk", ("Fk", "".join(t3(x, y, 4.75) for (x, y) in (
    (31.625, 7.875), (26.875, 15.625), (36.375, 15.625), (22.125, 23.375), (41.125, 23.375),
    (17.375, 31.125), (26.875, 31.125), (36.375, 31.125), (45.875, 31.125)))), at=END)
detail("zsnare", ("S1.6h", ticks(34, 20, 16.5, 18.8, 10, math.pi / 10)), ("S1h@.7", circ(34, 20, 11.5)))
detail("zhat", ("S1k@.45", "M15 15.6Q34 8 53 15.6M24 15.9Q34 12 44 15.9M15 23.4Q34 31 53 23.4M24 23.1Q34 27 44 23.1"), at=END)
detail("ztom", ("S1.3h", "M20 18.5V31.5M27 19.5V33M34 19.8V33.4M41 19.5V33M48 18.5V31.5"), ("S1h@.8", "M14 16.5A20 6.5 0 0 0 54 16.5"), at=2)
detail("pno", ("S1k@.45", "M26 8L52 12M26 13L56 18M26 18L56 23M26 23L47 27M26 28L40 31"), ("S1.2k@.6", "M25.5 6V34"), at=END)

detail("zclap", ("S1.4a@.7", "M15 13L19 16M53 13L49 16"))
detail("sampler", ("S1.6a", "M22.5 3.5H20V36.5H22.5M53 3.5H55.5V36.5H53"))
detail("rmat", ("S1k@.5", "M41 16V32M27 16V32"), at=END)
detail("vst3", ("Fk", rrect(27, 16, 3, 5, 1) + rrect(38, 16, 3, 5, 1)), at=END)

# how strong the glows are drawn (Ilja, third round: "a little bit less of a glow"); the two whose subject is light keep more
GLOW, GLOW_KEEP = 0.3, {"quasar": 0.8, "acen": 0.7}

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
           "// EMBLEM(type, hue, accent colour, plate 0 dark 1 solid 2 light)  then its layers:",
           "// LAYER(stroke width, 0 = fill, -1 = glow; colour 0 ink 1 accent 2 cut 3 hue; alpha; path)"]
    for t, name, hue, acc, layers, plate in E:
        out.append(f'EMBLEM("{t}", 0xff{hue[1:]}, 0xff{acc[1:]}, {PLATES.index(plate)})  // {name}')
        for st, d in layers:
            k, w, col, al = style(st)
            if k == "G": al = round(al * GLOW_KEEP.get(t, GLOW), 3)
            out.append(f'LAYER({float(w)!r}f, {col}, {float(al)!r}f, "{d}")')
    open(path, "w").write("\n".join(out) + "\n")

def shade(hexc, f):
    r, g, b = (int(hexc[i:i + 2], 16) for i in (1, 3, 5))
    m = (lambda v: round(v * f)) if f <= 1 else (lambda v: round(v + (255 - v) * (f - 1)))
    return "#%02x%02x%02x" % (m(r), m(g), m(b))

# the plates, the same numbers as devices/emblems.cpp: ground top, ground bottom, ink top, ink bottom, cut, hue parts
PLATES = ["dark", "solid", "light"]
def colours(hue, plate):
    if plate == "solid": return shade(hue, 1.08), shade(hue, 0.70), "#ffffff", shade(hue, 1.82), shade(hue, 0.42), shade(hue, 0.55)
    if plate == "light": return "#f6f3ec", "#dcd7cb", shade(hue, 0.86), shade(hue, 0.52), "#ece8de", shade(hue, 1.35)
    return shade(hue, 0.20), shade(hue, 0.07), shade(hue, 1.92), shade(hue, 1.30), shade(hue, 0.09), hue

def svg(e, w, uid):
    t, name, hue, acc, layers, plate = e
    g0, g1, i0, i1, cut, hc = colours(hue, plate)
    s = [f'<svg width="{w}" height="{w*40/68:g}" viewBox="0 0 68 40"><defs>'
         f'<linearGradient id="g{uid}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{g0}"/><stop offset="1" stop-color="{g1}"/></linearGradient>'
         f'<linearGradient id="i{uid}" gradientUnits="userSpaceOnUse" x1="0" y1="4" x2="0" y2="36"><stop offset="0" stop-color="{i0}"/><stop offset="1" stop-color="{i1}"/></linearGradient>'
         f'<clipPath id="c{uid}"><rect width="68" height="40" rx="5"/></clipPath>']
    body = [f'<g clip-path="url(#c{uid})"><rect width="68" height="40" fill="url(#g{uid})"/>']
    for n, (st, d) in enumerate(layers):
        k, lw, col, al = style(st)
        c = [f"url(#i{uid})", acc, cut, hc][col]
        if k == "G":
            if plate != "dark": continue  # only the dark plates glow
            al = round(al * GLOW_KEEP.get(t, GLOW), 3)
            s.append(f'<radialGradient id="r{uid}_{n}"><stop offset="0" stop-color="{c}" stop-opacity="{al}"/><stop offset="1" stop-color="{c}" stop-opacity="0"/></radialGradient>')
            body.append(f'<path d="{d}" fill="url(#r{uid}_{n})"/>')
        elif k == "F": body.append(f'<path d="{d}" fill="{c}" fill-opacity="{al}"/>')
        else: body.append(f'<path d="{d}" fill="none" stroke="{c}" stroke-opacity="{al}" stroke-width="{lw}" stroke-linecap="round" stroke-linejoin="round"/>')
    body.append(f'<rect x=".5" y=".5" width="67" height="39" rx="4.5" fill="none" stroke="#fff" stroke-opacity="{0.09 if plate == "dark" else 0}"/></g></svg>')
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
