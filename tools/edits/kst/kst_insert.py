"""task KST: put the Keystone block (kst_core.js + kst_ui.js) into index.html, after the end of task GDB (inside the main script's
top-level block, so fxDevHtml, sndWL, nbFxP, changed, stop and nbMIn can be wrapped, and GDB's tab layout used). Re-running replaces
the block (idempotent; on a rebase take main's index.html and run it again).
  python3 tools/edits/kst/kst_insert.py [index.html]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
HEAD = '''/* ===== task KST (Ilja, 19 Dec 2026: "start all 3 of them and also make the later stages for the same device"): Keystone ('kstone') =====
   A key-aware spectral reverb (docs/keystone.md): a feedback-delay-network reverb whose late tail goes through an FFT (4096, 4x overlap)
   that keeps only the notes of the song key, an own scale, the chord lane at the playhead, a MIDI track's notes or what it hears
   (Listen), and turns the rest down (Strength, Width). Freeze holds the tail as a pad that each new chord recolours; Shimmer feeds
   the kept notes an octave up back into the tail; Duck ducks the tail under the dry sound. The early reflections skip the FFT, so
   the dry sound and the first 60 ms have no latency (the masked tail starts 85 ms late, like a pre-delay).
   One AudioWorklet processor (kstCore, plain arithmetic; node runs it too) and the same code line for line in 421Thalamus
   (native/engine/core/dev_kstone.h; tools/native-lab/kst_check.py compares them sample for sample).
   CPU rules (docs/perf/cpu-rules.md): no loop, timer, canvas or light of its own; the ring is drawn by the shared device display loop
   from the reports the processor posts once per FFT hop (about 47 a second); 421Thalamus sends the same 64 numbers in its meter line.
   A silent input after the tail costs nothing (zeros). The chord timeline is worked out on the page once per edit (changed()), never
   per frame. Off switches: UI.kstDust=false (no dust in the picture), UI.gdbTabs=false (plain parameter list).
   Layout (Ilja's device standard, 9 Dec): picture on the left, parameters on the right in tabs, presets at the top of the parameter side. ===== */
'''
core = open(os.path.join(HERE, 'kst_core.js'), encoding='utf-8').read().rstrip('\n') + '\n'
ui = open(os.path.join(HERE, 'kst_ui.js'), encoding='utf-8').read().rstrip('\n') + '\n'
BLK = HEAD + core + '/* ---------- end of the Keystone DSP ---------- */\n' + ui + '/* ===== end task KST ===== */\n'
s = open(IDX, encoding='utf-8').read()
A, Z = '/* ===== task KST (', '/* ===== end task KST ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
ANCH = '/* ===== end task GDB ===== */\n'
assert s.count(ANCH) == 1, 'anchor'
s = s.replace(ANCH, ANCH + BLK)
open(IDX, 'w', encoding='utf-8').write(s)
print('task KST block inserted')
