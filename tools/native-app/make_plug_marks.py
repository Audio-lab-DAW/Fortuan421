#!/usr/bin/env python3
"""The marks of other makers' plug-ins in the browser: one mark per kind of plug-in (what it does).

Ilja, 24 Dec 2026: every VST gets "an actual logo or anything that is related to what the VST does", not a small picture of
its window, and graphics of our own. A plug-in's tile is its maker's colour and the mark of its kind: a reverb's echoing
arcs, an equaliser's curve, a drum machine's pads. Which kind a plug-in is, is worked out in devices/plug_marks.cpp (the
list of well-known plug-ins in plugins/plug_catalog.txt, its name, its category).

Every mark is drawn here on a 68 x 40 field as a few SVG paths, bold enough for the browser's 34 x 20 picture, and written
to native/app/devices/plug_marks.inc. Run after changing a mark:

    python3 tools/native-app/make_plug_marks.py            # writes plug_marks.inc
    python3 tools/native-app/make_plug_marks.py --sheet F  # also F.html, a sheet of all marks to look at

A layer is (style, path): "F" fills, "S3" strokes 3 wide; "a" = the tile's accent colour, "k" = the tile's own dark
(a cut-out), "@.5" = half see-through. Without a letter the mark is the light ink. No logo of another maker is drawn here.
"""
import math, os, re, sys

def circ(x, y, r):
    return f"M{x-r:g} {y:g}a{r:g} {r:g} 0 1 0 {2*r:g} 0a{r:g} {r:g} 0 1 0 {-2*r:g} 0Z"

def ell(x, y, rx, ry, rot=0):
    c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    x0, y0, x1, y1 = x - rx * c, y - rx * s, x + rx * c, y + rx * s
    return f"M{x0:.2f} {y0:.2f}A{rx:g} {ry:g} {rot:g} 1 0 {x1:.2f} {y1:.2f}A{rx:g} {ry:g} {rot:g} 1 0 {x0:.2f} {y0:.2f}Z"

def rrect(x, y, w, h, r):
    return (f"M{x+r:g} {y:g}h{w-2*r:g}a{r:g} {r:g} 0 0 1 {r:g} {r:g}v{h-2*r:g}a{r:g} {r:g} 0 0 1 {-r:g} {r:g}"
            f"h{-(w-2*r):g}a{r:g} {r:g} 0 0 1 {-r:g} {-r:g}v{-(h-2*r):g}a{r:g} {r:g} 0 0 1 {r:g} {-r:g}Z")

def arc(cx, cy, r, a0, a1):  # a part of a circle, angles in degrees, 0 = to the right, clockwise on screen
    x0, y0 = cx + r * math.cos(math.radians(a0)), cy + r * math.sin(math.radians(a0))
    x1, y1 = cx + r * math.cos(math.radians(a1)), cy + r * math.sin(math.radians(a1))
    return f"M{x0:.2f} {y0:.2f}A{r:g} {r:g} 0 {1 if abs(a1 - a0) > 180 else 0} 1 {x1:.2f} {y1:.2f}"

def bars(xs, hs, base=None, mid=None):  # upright lines: standing on `base`, or with their middle on `mid`
    out = []
    for x, h in zip(xs, hs):
        out.append(f"M{x:g} {base - h:g}V{base:g}" if base is not None else f"M{x:g} {mid - h / 2:g}V{mid + h / 2:g}")
    return "".join(out)

def sine(x0, x1, y, amp, waves):
    n = int(round(waves * 2))
    w = (x1 - x0) / n
    d = f"M{x0:g} {y:g}"
    for i in range(n):
        a = -amp if i % 2 == 0 else amp
        d += f"Q{x0 + w * (i + .5):g} {y + a * 2:g} {x0 + w * (i + 1):g} {y:g}"
    return d

M = []  # (kind, what it is, instrument?, layers)
def mark(kind, what, *layers, inst=False):
    M.append((kind, what, inst, layers))

# ------------------------------------------------------------------------------------------------------------ effects
mark("reverb", "Reverb",
     ("F", circ(17, 20, 4)),
     ("S3.4", arc(17, 20, 11, -52, 52)),
     ("S3.4@.7", arc(17, 20, 20, -46, 46)),
     ("S3.4@.42", arc(17, 20, 29, -38, 38)),
     ("S3.4a@.9", arc(17, 20, 38, -27, 27)))
mark("delay", "Delay, echo",
     ("S5.4", bars([16], [26], base=33)),
     ("S5.4@.72", bars([28], [19], base=33)),
     ("S5.4@.48", bars([40], [12], base=33)),
     ("S5.4a", bars([52], [5.5], base=33)))
mark("eq", "Equaliser",
     ("S1.6@.3", "M9 20H59"),
     ("S3.4", "M9 26C17 26 18 26 22 20C26 11 30 9 34 16C37 22 40 29 46 22C50 16 53 13 59 13"),
     ("Fa", circ(28.6, 11.6, 3.6)), ("Fa", circ(42.6, 25.6, 3.6)))
mark("comp", "Compressor",
     ("S1.8@.32", "M32 17L50 -1"),
     ("S3.8", "M12 35L31 17Q35 13.5 41 12.5L57 10"),
     ("Fa", circ(33.6, 14.6, 4)))
mark("limiter", "Limiter, clipper",
     ("S3.2a", "M9 9H59"),
     ("S3.4", "M10 31C14 31 15 15 19 15H25C29 15 30 31 34 31C38 31 39 15 43 15H49C53 15 54 31 58 31"))
mark("gate", "Gate, expander",
     ("S3.6@.34", bars([12, 18.2, 49.8, 56], [4, 7, 6, 3], mid=20)),
     ("S3.6", bars([24.5, 30.8, 37.2, 43.5], [18, 26, 22, 14], mid=20)),
     ("S1.8a", "M9 33.5H59M9 6.5H59"))
mark("transient", "Transient shaper",
     ("S3.6", "M10 31H20L25 6L30 23Q37 31 58 31"),
     ("Fa", circ(25, 6.4, 3.6)))
mark("multiband", "Multiband",
     ("F", rrect(12, 17, 13, 17, 3)),
     ("Fa", rrect(27.5, 6, 13, 28, 3)),
     ("F@.62", rrect(43, 12, 13, 22, 3)))
mark("dist", "Distortion, saturation",
     ("S4", "M10 32H19C29 32 35 8 45 8H58"),
     ("Fa", "M51.5 16L43.5 27.5H48.6L46 36.5L55.5 24H50.2L53.5 16Z"))
mark("amp", "Guitar amp, cabinet",
     ("S3.2", rrect(16, 5, 36, 30, 5)),
     ("F", circ(34, 23.5, 7.6)),
     ("Fk", circ(34, 23.5, 3)),
     ("Fa", circ(24, 10.8, 2.1)), ("Fa", circ(31, 10.8, 2.1)), ("Fa", circ(38, 10.8, 2.1)))
mark("tape", "Tape",
     ("S3.4", circ(21, 17, 9)), ("S3.4", circ(47, 17, 9)),
     ("Fa", circ(21, 17, 2.8)), ("Fa", circ(47, 17, 2.8)),
     ("S3", "M21 26H47"),
     ("S3@.5", "M12 34H56"))
mark("lofi", "Lo-fi, bit crusher",
     ("S3.6", "M10 22H16V13H23V7H31V13H37V22H43V31H51V25H58"),
     ("Fa", rrect(48.5, 8, 7, 7, 1.5)))
mark("filter", "Filter",
     ("S1.6@.3", "M9 33H59"),
     ("S3.8", "M10 18H26C33 18 35 8 39.5 8C44 8 46 20 52 33"),
     ("Fa", circ(39.5, 8.6, 3.8)))
mark("chorus", "Chorus, ensemble",
     ("S3@.4", sine(10, 58, 12, 4, 2)),
     ("S3.6", sine(10, 58, 20, 4, 2)),
     ("S3a@.9", sine(10, 58, 28, 4, 2)))
mark("phaser", "Phaser, flanger",
     ("S3.6", "M9 10H14C19 10 19 30 24 30C29 30 29 10 34 10C39 10 39 30 44 30C49 30 49 10 54 10H59"),
     ("Fa", circ(24, 30, 3.4)), ("Fa", circ(44, 30, 3.4)))
mark("trem", "Tremolo, auto-pan, rotary",
     ("F", "M9 20Q21.5 3 34 20Q21.5 37 9 20Z"),
     ("Fa", "M34 20Q46.5 8 59 20Q46.5 32 34 20Z"),
     ("S2k", sine(13, 30, 20, 2.6, 1)))
mark("pitch", "Pitch, tuning, harmoniser",
     ("S4", "M23 32V9M14.5 17.5L23 9L31.5 17.5"),
     ("S4a", "M45 8V31M36.5 22.5L45 31L53.5 22.5"))
mark("vocal", "Voice, vocoder, de-esser",
     ("F", rrect(27.5, 3, 13, 20, 6.5)),
     ("S3.2", "M21.5 15.5A12.5 12.5 0 0 0 46.5 15.5"),
     ("S3.2", "M34 28V35M26 35H42"),
     ("S1.8k", "M30.5 10H37.5M30.5 15H37.5"))
mark("stereo", "Stereo width, mid/side",
     ("F", "M29 20L12 8.5V31.5Z"),
     ("F", "M39 20L56 8.5V31.5Z"),
     ("S3a", "M34 5V35"))
mark("spatial", "Spatial, surround, 3D",
     ("S2.8@.8", ell(34, 20, 23, 8.5, -18)),
     ("F", circ(34, 20, 9)),
     ("Fa", circ(54.5, 12.4, 3.6)))
mark("analyzer", "Analyser, spectrum, scope",
     ("S3.6", bars([13, 19, 25, 31, 37, 43, 49, 55], [9, 17, 25, 19, 13, 22, 11, 6], base=33)),
     ("S2.2a", "M11 21C17 9 23 3 27 5C32 7 34 17 38 15C42 13 43 7 46 9C50 12 53 22 58 24"))
mark("meter", "Level and loudness meter",
     ("S3.4", arc(34, 31, 21, 198, 342)),
     ("S1.8@.5", "M34 6V11M18.5 12.6L21.4 16.6M49.5 12.6L46.6 16.6"),
     ("S3.6a", "M34 31L45.5 14.5"),
     ("F", circ(34, 31, 4)))
mark("strip", "Channel strip, console, mastering",
     ("S2.4@.36", "M19 5V35M34 5V35M49 5V35"),
     ("F", rrect(13, 10, 12, 7, 2.2)),
     ("Fa", rrect(28, 21, 12, 7, 2.2)),
     ("F", rrect(43, 7, 12, 7, 2.2)))
mark("restore", "Noise removal, repair",
     ("S2.8@.8", "M9 20L12 11L15 28L18 8L21 29L24 13L27 25L30 17L33 20"),
     ("S3.6a", "M33 20H59"),
     ("F", "M47 5l1.6 4.4l4.4 1.6l-4.4 1.6l-1.6 4.4l-1.6 -4.4l-4.4 -1.6l4.4 -1.6Z"))
mark("util", "Gain, utility, tools",
     ("S3.6", circ(34, 20, 13)),
     ("S3.8a", "M34 20L41.5 10.5"),
     ("S1.8@.5", "M13 20H16.5M51.5 20H55"))
mark("glitch", "Glitch, stutter, granular, multi-effect",
     ("F", rrect(14, 4, 15, 13, 3)),
     ("F@.45", rrect(33, 7, 15, 13, 3)),
     ("Fa", rrect(20, 21, 15, 13, 3)),
     ("F", rrect(39, 24, 15, 11, 3)))
mark("duck", "Sidechain, volume shaper",
     ("S3.6", "M10 9V31C13 18 18 10 27 9V31C30 18 35 10 44 9V31C46 23 50 15 58 12"),
     ("Fa", circ(10, 31, 3.2)), ("Fa", circ(27, 31, 3.2)), ("Fa", circ(44, 31, 3.2)))
mark("fx", "Effect",
     ("S3.2", "M7 20H19M49 20H61"),
     ("S3.2", rrect(19, 8, 30, 24, 6)),
     ("S3a", sine(25.5, 42.5, 20, 3.2, 1)))

# -------------------------------------------------------------------------------------------------------- instruments
mark("synth", "Synthesiser",
     ("S4", "M9 30L23 9V30L37 9V30L51 9V30"),
     ("Fa", circ(57, 30, 3)), inst=True)
mark("wavetable", "Wavetable synth",
     ("S2.8@.36", sine(22, 58, 10, 3.6, 1.5)),
     ("S3.2@.68", sine(16, 52, 19, 4, 1.5)),
     ("S3.8", sine(10, 46, 28, 4.4, 1.5)),
     ("Fa", circ(52.5, 28, 3)), inst=True)
mark("fm", "FM synth",
     ("S3", "M19 16V28.5H27.5M49 16V28.5H40.5"),
     ("F", rrect(11, 5, 16, 12, 3)),
     ("F", rrect(41, 5, 16, 12, 3)),
     ("Fa", rrect(26, 22.5, 16, 12, 3)), inst=True)
mark("sampler", "Sampler",
     ("S3.6", bars([20, 26, 32, 38, 44, 50], [8, 18, 26, 14, 20, 7], mid=20)),
     ("S2.6a", "M12 5V35M12 5H17M57 5V35M57 35H52"), inst=True)
mark("drums", "Drums, drum machine",
     ("F", rrect(11, 6, 10, 12, 2.6)), ("F@.5", rrect(23.3, 6, 10, 12, 2.6)), ("Fa", rrect(35.6, 6, 10, 12, 2.6)), ("F", rrect(47.9, 6, 10, 12, 2.6)),
     ("F@.5", rrect(11, 22, 10, 12, 2.6)), ("F", rrect(23.3, 22, 10, 12, 2.6)), ("F", rrect(35.6, 22, 10, 12, 2.6)), ("F@.5", rrect(47.9, 22, 10, 12, 2.6)),
     inst=True)
mark("kick", "Kick drum",
     ("S3.8", circ(34, 20, 14)),
     ("S2@.5", circ(34, 20, 9.2)),
     ("Fa", circ(34, 20, 5)), inst=True)
mark("piano", "Piano, keys",
     ("F", rrect(12, 6, 44, 28, 3.5)),
     ("S1.8k", "M23 19V34M34 19V34M45 19V34"),
     ("Fk", "M19.5 6h7v14.5h-7ZM30.5 6h7v14.5h-7ZM41.5 6h7v14.5h-7Z"),
     ("Fa", "M12 30.5h44v0a3.5 3.5 0 0 1 -3.5 3.5h-37a3.5 3.5 0 0 1 -3.5 -3.5Z"), inst=True)
_OX, _OH = [14, 22, 30, 38, 46, 54], [19, 9, 25, 13, 21, 7]  # the organ's drawbars hang from the top
mark("organ", "Organ",
     ("S2.6@.5", "".join(f"M{x:g} 5V{5 + h:g}" for x, h in zip(_OX, _OH))),
     ("F", "".join(rrect(x - 3.6, 5 + h, 7.2, 5, 1.6) for x, h in zip(_OX, _OH) if x != 30)),
     ("Fa", rrect(30 - 3.6, 30, 7.2, 5, 1.6)), inst=True)
mark("strings", "Strings, orchestra",
     ("S2.6", "M22 4V36M30 4V36M38 4V36M46 4V36"),
     ("S4a", "M10 28.5L58 11.5"),
     ("F", circ(58, 11.5, 2.6)), inst=True)
mark("brass", "Brass, woodwind",
     ("F", "M10 17H36C43 17 49 12.5 55 7V33C49 27.5 43 23 36 23H10Z"),
     ("Fa", rrect(16, 8, 4.6, 7, 1.6) + rrect(23, 8, 4.6, 7, 1.6) + rrect(30, 8, 4.6, 7, 1.6)),
     ("F", "M6 15.5h4v9h-4a2 2 0 0 1 -2 -2v-5a2 2 0 0 1 2 -2Z"), inst=True)
mark("guitar", "Guitar",
     ("F", "M34 35.5C27 28 18.5 17.5 20 10.5C21.5 3.5 46.5 3.5 48 10.5C49.5 17.5 41 28 34 35.5Z"),
     ("S2.6k", sine(26, 42, 14, 2.6, 1)),
     ("Fa", circ(34, 24.5, 2.4)), inst=True)
mark("bass", "Bass",
     ("S1.6@.3", "M9 20H59"),
     ("S5", "M10 20C16 2 28 2 34 20C40 38 52 38 58 20"),
     ("Fa", circ(34, 20, 3.4)), inst=True)
mark("atmos", "Pads, atmospheres, cinematic",
     ("F@.28", "M5 33Q34 -9 63 33Z"),
     ("F@.55", "M15 33Q34 4 53 33Z"),
     ("Fa", "M25 33Q34 17 43 33Z"),
     ("S2", "M5 33H63"), inst=True)
mark("seq", "Sequencer, arpeggiator, chords, notes",
     ("F@.3", rrect(10, 26, 9, 7, 2) + rrect(21, 7, 9, 7, 2) + rrect(32, 26, 9, 7, 2) + rrect(43, 16.5, 9, 7, 2) + rrect(54, 26, 5, 7, 2)),
     ("F", rrect(10, 16.5, 9, 7, 2) + rrect(21, 26, 9, 7, 2) + rrect(43, 7, 9, 7, 2)),
     ("Fa", rrect(32, 7, 9, 7, 2)), inst=True)
mark("modular", "Modular",
     ("S2.8", circ(17, 11, 5)), ("S2.8@.5", circ(17, 29, 5)), ("S2.8@.5", circ(51, 11, 5)), ("S2.8", circ(51, 29, 5)),
     ("S3.4a", "M17 11C25 36 43 4 51 29"), inst=True)
mark("library", "Sound library, workstation",
     ("F", "M34 3.5L55 13L34 22.5L13 13Z"),
     ("S3.2@.7", "M13 20.5L34 30L55 20.5"),
     ("S3.2a", "M13 27.5L34 37L55 27.5"), inst=True)
mark("inst", "Instrument",
     ("S3.4", circ(34, 20, 14)),
     ("S3.4a", sine(24.5, 43.5, 20, 3.4, 1)), inst=True)

def style(st):
    m = re.fullmatch(r"([FS])([\d.]*)([ak]?)(?:@([\d.]+))?", st)
    k, w, c, a = m.groups()
    return k, float(w or 0), {"": 0, "a": 1, "k": 2}[c], float(a or 1)

def write_inc(path):
    out = ["// made by tools/native-app/make_plug_marks.py: do not edit by hand (change the marks there and run it)",
           "// MARK(kind, for instruments, what it is)  then its layers:",
           "// LAYER(stroke width, 0 = fill; colour 0 ink 1 accent 2 cut; alpha; path)"]
    for kind, what, inst, layers in M:
        out.append(f'MARK("{kind}", {"true" if inst else "false"}, "{what}")')
        for st, d in layers:
            k, w, col, al = style(st)
            out.append(f'LAYER({float(w)!r}f, {col}, {float(al)!r}f, "{d}")')
    open(path, "w").write("\n".join(out) + "\n")

def shade(hexc, f):
    r, g, b = (int(hexc[i:i + 2], 16) for i in (1, 3, 5))
    m = (lambda v: round(v * f)) if f <= 1 else (lambda v: round(v + (255 - v) * (f - 1)))
    return "#%02x%02x%02x" % (m(r), m(g), m(b))

HUES = ["#3d7fd6", "#c2554a", "#2f9b7a", "#8c5fd0", "#c98a2b", "#2c9db3", "#c4568f", "#6f9a35"]
ACCENTS = ["#ffd166", "#7df9ff", "#ff9bd0", "#c8ff7a"]
def svg(m, w, uid, n, solid):
    kind, what, inst, layers = m
    hue, acc = HUES[n % len(HUES)], ACCENTS[n % len(ACCENTS)]
    if solid: g0, g1, i0, i1, cut = shade(hue, 1.0), shade(hue, 0.66), "#ffffff", shade(hue, 1.8), shade(hue, 0.4)
    else: g0, g1, i0, i1, cut = shade(hue, 0.24), shade(hue, 0.09), shade(hue, 1.92), shade(hue, 1.36), shade(hue, 0.11)
    if solid: acc = shade(hue, 0.3)
    s = [f'<svg width="{w}" height="{w*40/68:g}" viewBox="0 0 68 40"><defs>'
         f'<linearGradient id="g{uid}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{g0}"/><stop offset="1" stop-color="{g1}"/></linearGradient>'
         f'<linearGradient id="i{uid}" gradientUnits="userSpaceOnUse" x1="0" y1="4" x2="0" y2="36"><stop offset="0" stop-color="{i0}"/><stop offset="1" stop-color="{i1}"/></linearGradient>'
         f'<clipPath id="c{uid}"><rect width="68" height="40" rx="5"/></clipPath></defs>']
    s.append(f'<g clip-path="url(#c{uid})"><rect width="68" height="40" fill="url(#g{uid})"/>')
    for st, d in layers:
        k, lw, col, al = style(st)
        c = [f"url(#i{uid})", acc, cut][col]
        if k == "F": s.append(f'<path d="{d}" fill="{c}" fill-opacity="{al}"/>')
        else: s.append(f'<path d="{d}" fill="none" stroke="{c}" stroke-opacity="{al}" stroke-width="{lw}" stroke-linecap="round" stroke-linejoin="round"/>')
    s.append('</g></svg>')
    return "".join(s)

def sheet(path):
    h = ['<html><body style="margin:0;background:#15161a;color:#e8eaf0;font:15px Inter,Helvetica,Arial,sans-serif"><div style="padding:24px;width:1500px">',
         '<div style="display:grid;grid-template-columns:repeat(6,1fr);gap:18px 14px">']
    for i, m in enumerate(M):
        h.append(f'<div>{svg(m, 204, "a%d" % i, i, i % 3 == 2)}<div style="display:flex;align-items:center;gap:9px;margin-top:8px">'
                 f'{svg(m, 34, "b%d" % i, i, i % 3 == 2)}{svg(m, 34, "c%d" % i, i + 3, i % 3 != 2)}<span>{m[1]}</span></div></div>')
    h.append("</div></div></body></html>")
    open(path + ".html", "w").write("".join(h))

if __name__ == "__main__":
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    write_inc(os.path.join(root, "native/app/devices/plug_marks.inc"))
    if "--sheet" in sys.argv: sheet(sys.argv[sys.argv.index("--sheet") + 1])
    print(len(M), "marks")
