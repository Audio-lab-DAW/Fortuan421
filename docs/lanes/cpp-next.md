# task CPP: the page's maths in 421Thalamus (Ilja, 20 Dec 2026: "port everything ... seamlessly")
Rules: each job = a port of the page's own function to the bit (doubles for JS numbers, floats for Float32Array stores,
al::js maths, -ffp-contract=off); the page's JS stays as the fallback (web preview, old engine, any error); off switch
UI.cppX=false (all) and UI.cpp<Stage>=false; one engine change per native build.

Plumbing (stage 1, alengine 1.65, v1.769):
- engine: {"cmd":"ajob","kind",...,"in":<wav>,"out":<f32>} on 2 low-priority job threads (native/engine/jobs/ajob.h); answer
  when done (with req): parts [[name,len],...] = consecutive float32 in the out file. caps "ajob": kinds list.
- shell: ipc 'al:native-job' (desktop/native-engine.js) writes the audio once by key (same file as the project send), reads parts.
- preload: nativeEngine.job(kind, {key,sr,ch?}, opts). page: cppJob(kind,buf,o) (queues per key; adds key to NBE.sentKeys).
- page block: tools/edits/cpp/cpp_block.js via cpp_edit.py (end of main block, before #bUndo move).
- checks: tools/native-lab/ajob_same_check.js (page fn from index.html vs alajob, bits), ajob_check.py (in ci_local),
  tools/ui-tests/taskCPP.py (ALAJOB=... page wiring, fallback, save fill).

Stages:
1. DONE wave: peaks() (async fill in place, pfPeaksEnc fills first), dsBandJob (bands + LQW body). Buffers < 262144 frames stay on page.
2. loudness map maths (mapAnalyze K-filter + cells after renderMix), warp worker 'ons' hits, sbxFeat/sbxChroma (find similar, chords).
3. warp renders: Smooth WSOLA, Beats, Re-Pitch, Complex (Signalsmith source native), Complex High (wse_high.h).
4. Pitch Editor (a2mCore analysis, PSOLA stage), clip device renders (CDV stages).
5. master spectrum (nbMSpec FFT) + scope values ready-made from the engine.
