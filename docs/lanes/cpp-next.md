# task CPP: the page's maths in 421Thalamus (Ilja, 20 Dec 2026: "port everything ... seamlessly")
Ilja 20 Dec 23:45: the whole app moves to C++ later: keep the JS fallbacks minimal, the engine ports are what lasts.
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
2. DONE (alengine 1.66, v1.773) kinds hits (wrpOns wrapper -> warpDone), listen (sbxAnalyseFile wrapper: sbxFeat, sbxChroma, ftsbChroma
   on the first 30 s, src.tmp audio), map (cppMapCells hook in mapAnalyze, cc = engine cells). Answers with small results carry
   "res" (JSON, %.17g; NaN as a string). Unknown kind = that kind stays on the page (CPP.nk). Off UI.cppHits/cppListen/cppMap.
3a. DONE (alengine 1.67, v1.774) kind warp: warpRender (Smooth/Tones/Texture), wrpBeats, wrpPitch (aj_warp.h); the warp worker's
   postMessage is patched (cppWarpOk/cppWarp), answers go through warpDone. Off UI.cppWarp.
3b. DONE (alengine 1.68, v1.775) kind cx: native/third_party/signalsmith (stretch + linear stft/fft, MIT) driven as wseCx (aj_cx.h,
   includes tools/edits/wse/wse_high.h), guard = wrpGuard. Same by ear: first 0.2 s within 90+ dB, then phase drift; spectra 45+ dB. Off UI.cppCx.
4. DONE (alengine 1.69, v1.782) kinds a2m (a2mCore: Audio to MIDI + Pitch Editor analysis) and cpe (cpeWRender), aj_pitch.h;
   clip Transpose (cdvCall 'pitch' with wse) rides on kind cx. Bit-identical. Off UI.cppA2m / UI.cppCpe / UI.cppCdv.
5. NOT ported (decided 21 Dec): scopes/meters already use engine values; nbMSpec over the JSON pipe costs more than the page FFT,
   and the full C++ app (NUI) replaces it. Left for the C++ app: clip repair/spectral (cdrW*), other clip FX renders, slices.
Ilja 21 Dec: the C++ app need not match the web bit for bit; working and sounding right is enough.
