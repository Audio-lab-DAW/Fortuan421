#!/usr/bin/env python3
"""task PCR 1 (Ilja, 12 Dec 2026): every dial (.kn) is a round screen sunk into its panel, like the volume, pan and level screens of a
track: dark floor, the upper wall dark with a short soft shadow under it, the lower wall catching the room's light, a lit lip outside.
What a lit button near it adds is already the light engine's work (LSP_MAP '.kn>svg' -2.5: the far wall of the dial is lit).
Run from the repository root: python3 tools/edits/pcr/pcr_dials.py   (patches tools/edits/taskLSP8_block.js, then run taskLSP_sync.py)
Off: document.body.classList.add('pcrDialOff') or UI.pcrDial=false. Off in Lightest (body.fxmin)."""
import io, os
H = os.path.dirname(os.path.abspath(__file__)); F = os.path.join(H, '..', 'taskLSP8_block.js')
s = io.open(F, encoding='utf-8').read()
A0, A1 = "  /* task PCR 1 dials >>> */", "/* <<< task PCR 1 */\n"
if A0 in s: i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "  '.lspL .lspF{opacity:.055;"
assert s.count(anchor) == 1
K = "html body:not(.fxmin):not(.pcrDialOff) .kn>svg"
css = (K + "{box-sizing:content-box;padding:2px;margin:-2px;border-radius:50%;background:radial-gradient(circle at 50% 60%,#1d212c 0,#141720 58%,#0c0d13 100%);"
       "box-shadow:0 1px 0 rgba(255,255,255,.16),0 -.5px 0 rgba(0,0,0,.55),inset 0 0 0 .5px rgba(0,0,0,.7),inset 0 1px 0 0 rgba(0,0,0,.7),inset 0 -1px 0 0 rgba(255,255,255,.13),"
       "inset 0 4px 3.5px -1.5px rgba(0,0,0,.62),inset 0 8px 7px -4px rgba(0,0,0,.34),inset 0 -5px 5px -4px rgba(150,175,230,.07)}"
       + K + " .kb{stroke:#2b2f3b}")
s = s.replace(anchor, A0 + "'" + css + "'+" + A1 + anchor)
io.open(F, 'w', encoding='utf-8', newline='').write(s)
print('task PCR 1 dials: block patched')
