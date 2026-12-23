#!/usr/bin/env python3
"""The instrument emblems of the browser: one logo-like mark per instrument.

Every emblem is drawn here on a 68 x 40 field (the browser's small picture, 1.7 : 1) as a few SVG paths, and written to
native/app/devices/emblems.inc, which devices/emblems.cpp draws. Run after changing a mark:

    python3 tools/native-app/make_emblems.py            # writes emblems.inc
    python3 tools/native-app/make_emblems.py --sheet F  # also F.html, a sheet of all marks to look at

A layer is (style, path): style "F" fills, "S3" strokes 3 wide; "a" = the emblem's accent colour, "k" = the tile's own
dark (a cut-out), "@.5" = half see-through. Without a letter the mark is the light ink.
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

E = []  # (type, name, tile colour, accent colour, layers)
def emblem(t, name, tile, accent, *layers):
    E.append((t, name, tile, accent, layers))

W = 3.4  # the house line

# ---------------------------------------------------------------------------------------------------- Synths (blues)
emblem("saw", "Saw lead", "#2f6bff", "#ffd166",
       ("S2.2@.45", "M14 31L32 13V31L50 13V31"),
       ("S3.6", "M9 29L29 9V29L49 9V29L59 19"))
emblem("square", "Square lead", "#3d5afe", "#7df9ff",
       ("S3.6", "M8 28H19V11H33V28H47V11H60"),
       ("Fa", rrect(22.5, 16, 7, 7, 1.5)))
emblem("pad", "Soft pad", "#5b6cff", "#ffc8f0",
       ("F@.35", "M8 31Q34 -6 60 31Z"),
       ("F@.6", "M17 31Q34 6 51 31Z"),
       ("Fa", "M26 31Q34 17 42 31Z"))
emblem("strings", "Strings", "#2a7de1", "#ffcf7a",
       ("S2.6", "M21 6Q19 20 21 34M30 6Q28.5 20 30 34M39 6Q40.5 20 39 34M48 6Q50 20 48 34"),
       ("S3.4a", "M10 27L58 12"))
emblem("pluck", "Pluck", "#1f8fff", "#ffffff",
       ("S1.8@.45", "M8 29H60"),
       ("S3.4", "M8 29L25 9L60 29"),
       ("Fa", circ(25, 9, 4.2)))
emblem("keys", "Soft keys", "#4a63d8", "#ffd9a0",
       ("F", rrect(11, 7, 10, 26, 2) + rrect(23, 7, 10, 26, 2) + rrect(35, 7, 10, 26, 2) + rrect(47, 7, 10, 26, 2)),
       ("Fk", rrect(18.5, 6, 7, 16, 1.5) + rrect(42.5, 6, 7, 16, 1.5)),
       ("Fa", rrect(30.5, 6, 7, 16, 1.5)))
emblem("plant", "Plant", "#1aa37a", "#d6ff7a",
       ("S3.2", "M34 35V17"),
       ("F", "M34 21C23 21 16 15 16 6C27 6 34 12 34 21Z"),
       ("Fa", "M34 27C43 27 52 22 52 13C42 13 34 18 34 27Z"))
emblem("wtab", "Wavetable", "#2456e6", "#8ff0ff",
       ("S2.6@.3", "M16 31C22 23 28 23 34 31S46 39 52 31"),
       ("S3@.6", "M12 22C19 12 26.5 12 34 22S49 32 56 22"),
       ("S3.6a", "M8 13C16.5 1 25.5 1 34 13S51.5 25 60 13"))
emblem("vfm", "Vector FM", "#6a4cff", "#7dffd0",
       ("S2.8@.5", "M44 9Q28 7 12 14M52 21Q36 18 20 25M40 31Q28 30 12 33"),
       ("F", circ(44, 9, 4) + circ(40, 31, 3.4)),
       ("Fa", circ(52, 21, 4.8)))
emblem("fm6", "FM6", "#3046c9", "#ffb74a",
       ("S2@.5", "M47 20L40.5 31.3H27.5L21 20L27.5 8.7H40.5ZM21 20H47M27.5 8.7L40.5 31.3M40.5 8.7L27.5 31.3"),
       ("F", circ(47, 20, 3.6) + circ(40.5, 31.3, 3.6) + circ(27.5, 31.3, 3.6) + circ(21, 20, 3.6) + circ(40.5, 8.7, 3.6)),
       ("Fa", circ(27.5, 8.7, 4.2)),
       ("Fk", circ(34, 20, 3.4)))
emblem("orb", "Orbit", "#1b3fa8", "#ffe08a",
       ("S2.6@.6", ell(34, 20, 24, 8, -18)),
       ("Fa", circ(34, 20, 6.5)),
       ("F", circ(55.5, 11.5, 3.6)))
emblem("bball", "Bounce", "#3b82f6", "#ffe27a",
       ("S3", "M8 32Q16 -4 24 32Q31 8 38 32Q43.5 17 49 32Q52.5 24 56 32"),
       ("Fa", circ(16, 12, 4.6)))
emblem("venom", "Ballistic", "#4338ca", "#ff5d73",
       ("F", "M27 12H42C50 12 56 16 60 20C56 24 50 28 42 28H27Z"),
       ("S3.2a", "M10 13H21M5 20H21M12 27H21"))

# ---------------------------------------------------------------------------------------------- Bass & acid (greens)
emblem("sub", "Sub bass", "#0f9d6b", "#c8ffe4",
       ("S6", "M9 20C16 1 27 1 34 20S52 39 59 20"))
emblem("bass", "Square bass", "#1f8a4c", "#d7ff5e",
       ("S3.4", rrect(20, 6, 28, 28, 4)),
       ("Fa", rrect(28, 14, 12, 12, 2)))
emblem("reese", "Reese bass", "#0e8f8f", "#baff6b",
       ("S3", circ(27, 20, 11) + circ(41, 20, 11)),
       ("Fa", "M34 11.5A11 11 0 0 1 34 28.5A11 11 0 0 1 34 11.5Z"))
emblem("acid", "Acid", "#7ac70c", "#143a00",
       ("F", "M34 3C39 12 47 19 47 26A13 12 0 0 1 21 26C21 19 29 12 34 3Z"),
       ("S2.6a", "M27.5 26Q34 32.5 40.5 26"),
       ("Fa", circ(29.5, 21, 1.7) + circ(38.5, 21, 1.7)))
emblem("growl", "Growl", "#138a36", "#ffef5a",
       ("F", "M9 6H59L53.5 17L47 8L40.5 17L34 8L27.5 17L21 8L14.5 17Z"),
       ("Fa", "M9 34H59L56 24L50 32L44 23L37.5 32L30.5 23L24 32L18 23L12 28Z"))
emblem("sbass", "Sub", "#0b7a5e", "#7dffc3",
       ("Fa", rrect(11, 5, 7, 30, 2)),
       ("F", rrect(22, 17, 6, 18, 2) + rrect(32, 23, 6, 12, 2) + rrect(42, 27, 6, 8, 2) + rrect(52, 30, 5, 5, 2)))
emblem("psyb", "Psy Bass", "#00a36c", "#f5ff66",
       ("S3", "M34 20a2.5 2.5 0 0 1 5 0a5 5 0 0 1 -10 0a7.5 7.5 0 0 1 15 0a10 10 0 0 1 -20 0a12.5 12.5 0 0 1 25 0"),
       ("Fa", circ(34, 20, 2.2)))
emblem("crk", "Fractal", "#2e9e4f", "#eaffd0",
       ("F", "M34 4L53 35H15Z"),
       ("Fk", "M24.5 19.5H43.5L34 35ZM29.25 11.75H38.75L34 19.5ZM19.75 27.25H29.25L24.5 35ZM38.75 27.25H48.25L43.5 35Z"))
emblem("acen", "Proxima Centauri", "#0c5d57", "#ff8a3d",
       ("S1.8@.45", "M12 31A30 30 0 0 1 56 9"),
       ("Fa", star4(31, 21, 15)),
       ("F", circ(54, 10, 3.4)))

# ------------------------------------------------------------------------------------- Drums & percussion (reds)
pads = "".join(rrect(17.5 + 8.5 * i, 3.5 + 8.5 * j, 6.5, 6.5, 1.6) for j in range(4) for i in range(4) if (i, j) not in ((0, 3), (2, 1), (3, 0)))
lit = "".join(rrect(17.5 + 8.5 * i, 3.5 + 8.5 * j, 6.5, 6.5, 1.6) for (i, j) in ((0, 3), (2, 1), (3, 0)))
emblem("drums", "Drum kit", "#e5484d", "#ffe066", ("F@.85", pads), ("Fa", lit))
emblem("perc", "Percussion", "#d9622b", "#fff1c9",
       ("F", rrect(9, 25, 50, 7, 3)),
       ("S3", "M54 5L39 17"),
       ("Fa", circ(37, 18.5, 5)))
emblem("kick", "Kick designer", "#c2255c", "#ffd43b",
       ("S3.6", circ(34, 20, 14)),
       ("S2@.5", circ(34, 20, 8.5)),
       ("Fa", circ(34, 20, 4.6)))
emblem("zsnare", "Snare designer", "#f0503a", "#fff3bf",
       ("S3.2", circ(34, 20, 14)),
       ("S2.6a", "M23 20l2.75 -5l5.5 10l5.5 -10l5.5 10l2.75 -5"))
emblem("zclap", "Clap designer", "#e8590c", "#fff3bf",
       ("S5.5", "M17 32L29.5 18M51 32L38.5 18"),
       ("S2.6a", "M34 5V12M23 7L26.5 13M45 7L41.5 13"))
emblem("zhat", "Hat designer", "#f59f00", "#3b2a00",
       ("S2@.7", "M34 3V37"),
       ("F", "M9 17Q34 3 59 17Z"),
       ("F@.75", "M9 22Q34 36 59 22Z"),
       ("Fa", circ(34, 12.5, 1.9)))
emblem("ztom", "Tom designer", "#d6336c", "#ffd8a8",
       ("S3", "M14 13V27A20 6.5 0 0 0 54 27V13"),
       ("Fa", ell(34, 13, 20, 6.5)),
       ("S3", ell(34, 13, 20, 6.5)))
emblem("quasar", "Quasar", "#3a0d12", "#ff8f5a",
       ("S1.6a@.55", "M34 2V38"),
       ("Fa@.35", ell(34, 20, 29, 6)),
       ("Fa", ell(34, 20, 22, 2.6)),
       ("F", circ(34, 20, 10.5)),
       ("Fk", circ(34, 20, 8.4)))

# ------------------------------------------------------------------------------------------------- Physical (golds)
emblem("rmat", "Resonant Matter", "#a8842c", "#fff0b8",
       ("Fa", "M34 20L48 12V28L34 36Z"),
       ("S2.8", "M34 4L48 12V28L34 36L20 28V12ZM20 12L34 20L48 12M34 20V36"))
emblem("fila", "Filament", "#b86e14", "#fff6d6",
       ("S3.4", "M10 9V31M58 9V31"),
       ("S3a", "M10 20H16q3 -17 6 0t6 0t6 0t6 0t6 0t6 0H58"))
emblem("mlth", "Monolith", "#6b5a3a", "#ffd88a",
       ("S1.8@.5", "M7 35H61"),
       ("F", "M26 4H40V35H26Z"),
       ("F@.45", "M40 4L46 8V35H40Z"),
       ("Fa", circ(54, 10, 3.2)))
g = [(x, y) for y in (8, 20, 32) for x in (16, 34, 52)]
emblem("latt", "Lattice", "#94783a", "#ffffff",
       ("S1.8@.55", "M16 8H52M16 32H52M16 8V32M52 8V32M16 20L34 15L52 20M34 8V15M34 15V32"),
       ("F", "".join(circ(x, y, 2.8) for (x, y) in g if (x, y) != (34, 20))),
       ("Fa", circ(34, 15, 4.4)))
emblem("topo", "Topograph", "#7d7a2e", "#f2ffb0",
       ("S2.2@.5", "M34 4C52 4 61 13 59 22C57 33 43 37 29 36C15 35 7 27 9 17C11 9 21 4 34 4Z"),
       ("S2.4", "M35 11C46 11 52 16 51 21.5C50 28 41 30.5 32 29.5C23 28.5 17 24 18 18C19 13.5 26 11 35 11Z"),
       ("Fa", "M36 17C41 17 43.5 19 43 21.5C42.5 24 38 25 34 24.5C29.5 24 26.5 22 27.5 19.5C28.5 17.5 32 17 36 17Z"))
emblem("pno", "Piano", "#2b2620", "#f3d9a4",
       ("Fa", "M12 5H38C52 5 58 13 58 20C58 27 50 28 45 30C40 32 40 35 33 35H12Z"),
       ("Fk", rrect(15, 8, 8, 24, 1)),
       ("S1.4", "M15 12H23M15 16H23M15 20H23M15 24H23M15 28H23"))

# ------------------------------------------------------------------------------------------------- Sampling (cyans)
hs = [6, 14, 24, 30, 18, 26, 12, 20, 8, 4]
emblem("sampler", "Sampler", "#0e8fb8", "#ffe066",
       ("F", "".join(rrect(10 + 5 * i, 20 - h / 2, 3.2, h, 1.6) for i, h in enumerate(hs) if i != 3)),
       ("Fa", rrect(25, 5, 3.2, 30, 1.6)))
emblem("emit", "Emit", "#1273de", "#9dfff0",
       ("Fa", circ(13, 20, 5.2)),
       ("F", circ(26, 15.5, 3) + circ(26, 24.5, 3)),
       ("F@.75", circ(38, 11, 2.5) + circ(38, 20, 2.5) + circ(38, 29, 2.5)),
       ("F@.5", circ(49, 7, 2) + circ(49, 15.7, 2) + circ(49, 24.3, 2) + circ(49, 33, 2)),
       ("F@.3", circ(58, 12, 1.5) + circ(58, 20, 1.5) + circ(58, 28, 1.5)))
emblem("vgrain", "Vector Grain", "#0aa5a5", "#ffffff",
       ("F@.45", "".join(rrect(11 + 10 * i, 6 + 10 * j, 5, 5, 1.2) for j in range(3) for i in range(5) if (i + j) % 2 == 0 or i == 4)),
       ("S3.2a", "M16 31L50 10"),
       ("Fa", "M56 6L52.5 16.5L45.5 6.5Z"))

# ---------------------------------------------------------------------------------------------------- Voice (pinks)
emblem("vxsyn", "Sing Synth", "#e64980", "#fff0f6",
       ("F", rrect(28.5, 4, 11, 20, 5.5)),
       ("S2.8", "M23 17a11 11 0 0 0 22 0M34 28V35M27 35H41"),
       ("S2.6a", "M15 10Q10 17 15 24M53 10Q58 17 53 24"))
emblem("vxkit", "Mouth Kit", "#c2255c", "#ffe3ec",
       ("F", "M9 19C17 9 27 7 34 11.5C41 7 51 9 59 19C50 33 18 33 9 19Z"),
       ("Fk", "M17 19Q34 14.5 51 19Q34 28 17 19Z"),
       ("Fa", rrect(27, 17.2, 6, 4, 1) + rrect(35, 17.2, 6, 4, 1)))
n1, n2, n3 = [(15, 11), (15, 29)], [(34, 7), (34, 20), (34, 33)], [(53, 11), (53, 29)]
links = "".join(f"M{a[0]} {a[1]}L{b[0]} {b[1]}" for a in n1 for b in n2) + "".join(f"M{a[0]} {a[1]}L{b[0]} {b[1]}" for a in n2 for b in n3)
emblem("cortex", "Cortex", "#ae3ec9", "#ffd6ff",
       ("S1.6@.5", links),
       ("F", "".join(circ(x, y, 3.4) for (x, y) in n1 + n2 + [n3[1]])),
       ("Fa", circ(53, 11, 4.6)))

# ------------------------------------------------------------------------------------------- FX, modular, plug-ins
emblem("sfx", "FX", "#59606e", "#ffd43b",
       ("S3.6", "M7 33C28 33 42 28 50 13"),
       ("Fa", star4(52, 11, 10, 0.2)))
emblem("grid", "Grid", "#7b4bd6", "#ffd166",
       ("S3", "M15 11C15 42 53 42 53 11"),
       ("S3a", "M28 11C28 27 41 27 41 11"),
       ("F", circ(15, 10, 4.6) + circ(53, 10, 4.6)),
       ("Fa", circ(28, 10, 4) + circ(41, 10, 4)))
emblem("vst3", "VST3 plug-in", "#4a5262", "#b9c4d8",
       ("S3.2", "M28 5V13M40 5V13M34 30V37"),
       ("F", "M22 12H46V19A12 12 0 0 1 22 19Z"))


def style(st):
    kind, rest = st[0], st[1:]
    col, alpha, w = 0, 1.0, 0.0
    if "@" in rest:
        rest, a = rest.split("@")
        alpha = float(a)
    if rest.endswith("a"): col, rest = 1, rest[:-1]
    elif rest.endswith("k"): col, rest = 2, rest[:-1]
    if kind == "S": w = float(rest)
    return kind, w, col, alpha

def write_inc(path):
    out = ["// made by tools/native-app/make_emblems.py: do not edit by hand (change the marks there and run it)",
           "// EMBLEM(type, tile colour, accent colour)  then its layers: LAYER(stroke width or 0 = fill, colour 0 ink 1 accent 2 cut, alpha, path)"]
    for t, name, tile, acc, layers in E:
        out.append(f'EMBLEM("{t}", 0xff{tile[1:]}, 0xff{acc[1:]})  // {name}')
        for st, d in layers:
            k, w, col, al = style(st)
            out.append(f'LAYER({float(w)!r}f, {col}, {float(al)!r}f, "{d}")')
    open(path, "w").write("\n".join(out) + "\n")

def shade(hexc, f):
    r, g, b = (int(hexc[i:i + 2], 16) for i in (1, 3, 5))
    m = (lambda v: round(v * f)) if f <= 1 else (lambda v: round(v + (255 - v) * (f - 1)))
    return "#%02x%02x%02x" % (m(r), m(g), m(b))

def svg(e, w, uid):
    t, name, tile, acc, layers = e
    s = [f'<svg width="{w}" height="{w*40/68:g}" viewBox="0 0 68 40"><defs><linearGradient id="g{uid}" x1="0" y1="0" x2="1" y2="1">'
         f'<stop offset="0" stop-color="{shade(tile,1.16)}"/><stop offset="1" stop-color="{shade(tile,0.62)}"/></linearGradient>'
         f'<clipPath id="c{uid}"><rect width="68" height="40" rx="5"/></clipPath></defs><g clip-path="url(#c{uid})"><rect width="68" height="40" fill="url(#g{uid})"/>']
    for st, d in layers:
        k, lw, col, al = style(st)
        c = ["#f6f8fc", acc, shade(tile, 0.45)][col]
        if k == "F": s.append(f'<path d="{d}" fill="{c}" fill-opacity="{al}"/>')
        else: s.append(f'<path d="{d}" fill="none" stroke="{c}" stroke-opacity="{al}" stroke-width="{lw}" stroke-linecap="round" stroke-linejoin="round"/>')
    s.append("</g></svg>")
    return "".join(s)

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
