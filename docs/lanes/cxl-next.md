# Cortex lab lanes (CX-L*): cheat sheet

- Read first: docs/cortex-plan.md (stages, Block P), docs/cortex-dsp.md (the formulas: the engine's contract), tools/cortex-lab/README.md.
- Lab: tools/cortex-lab/ (Python, PyTorch BSD-3, numpy; SwiftF0 MIT for labels). Venv outside the repo; work files in $CX_WORK (/tmp/cortex-work).
- Training audio: only our own devices, rendered by 421Thalamus's C++ (render_dev.cpp + al_instruments objects); presets from tools/native-lab/api_inst_presets_dump.js.
- Any formula change = new `arch` string + docs/cortex-dsp.md in the same push + new refs (export.py).
- Models: tools/cortex-lab/models/*.cortex (base, proxima-beam, psy-bass; -light = GRU 64). Refs: tools/cortex-lab/refs/*.cxref.

## Done
- CX-L1 (15 Dec): tracker Live/Studio + loudness/brightness, decoder GRU 128/64, base on six devices, two fine-tunes, .cortex v1, refs, docs/cortex-listen.html.

## Next (CX-L2, Opus, after CX-L1; no engine change)
1. Wavetable layer (16 learned waves) and shaper layer (NEWT-style) in ddsp.py + refsynth.py; header `layers` lists them; arch ddsp-gru128-v2.
2. Room: short learned impulse per model (tensor `room`), as in DDSP.
3. Train at 32 or 48 kHz if Ilja hears the 12 kHz top missing (raise band_hz).
4. Performer: GRU 64 from note on/off + velocity to f0/loudness curves (vibrato, scoops, swells), trained on the same renders.
5. Starter set v2: real instruments from Ilja's own recordings AND openly licensed sets (Ilja, 15 Dec: both); licence table per set.
6. Low notes (Ilja, 15 Dec: yes): Live switch off by default; measure a low-note tracker setting for CX-E2.
