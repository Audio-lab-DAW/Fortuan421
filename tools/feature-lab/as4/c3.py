#!/usr/bin/env python3
"""task AS4 C3: puts Proxima Centauri's cockpit into index.html right after the 'task AS4 C2' block (run c1.py and c2.py first).
The block is lane AS2's drop-in tools/as-lab/as_cockpit.js as it is (one top-level name, asCockpit) followed by c3_block.js (the
wiring: settings in and out, the engine's report, the frame scheduler, the Cockpit / Plain switch). Re-runnable: an existing
'task AS4 C3' block is replaced. Bumps VERSION when given one.
   python3 tools/feature-lab/as4/c3.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
s = open(F, encoding='utf-8').read()
ck = open(os.path.join(ROOT, 'tools', 'as-lab', 'as_cockpit.js'), encoding='utf-8').read().rstrip('\n') + '\n'
assert ck.count('\nfunction asCockpit(') == 1 and '</script' not in ck, 'as_cockpit.js: one asCockpit, no script end'
wire = open(os.path.join(HERE, 'c3_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
A0, A1 = "/* ===== task AS4 C3:", "/* ===== end task AS4 C3 ===== */\n"
head = ("/* ===== task AS4 C3: Proxima Centauri's cockpit (lane AS2's drop-in tools/as-lab/as_cockpit.js, docs/alpha-centauri-cockpit.md)\n"
        "   put in front of the plain panel, with a switch Cockpit / Plain kept for small screens and for accessibility (UI.as4View).\n"
        "   It moves with 421Thalamus's display report (the meter line's \"di\" under the track id), draws only inside the frame\n"
        "   scheduler's frames (PX_HOOKS.busy) while it is on screen and something moves, caches its still console, and draws nothing\n"
        "   while idle, hidden or folded. ===== */\n")
blk = head + ck + wire + A1
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* ===== end task AS4 C2 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of task AS4 C2'
k = s.index(anchor) + len(anchor)
s = s[:k] + blk + s[k:]
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('AS4 C3 in', F, 'version', VER or '(unchanged)')
