# Cortex lab (task CX-L1, 15 December 2026)

Python lab for the Cortex device (docs/cortex-device.md, plan docs/cortex-plan.md, formulas docs/cortex-dsp.md). No app code
and no engine change: it makes the feature extractor's reference, the models, the `.cortex` files and the reference outputs
that the engine stages (CX-E1, CX-E2) check against. Everything open source: PyTorch (BSD-3), numpy/scipy (BSD), SwiftF0 (MIT)
for training labels; training audio only from our own devices rendered by 421Thalamus.

## What is here

| File | What |
|---|---|
| `render_dev.cpp` | renders monophonic phrases through 421Thalamus's instruments (the app's own C++), the training audio |
| `make_data.py` | the starter set v1 (six devices, their presets, pitch ranges, phrase styles), renders and labels it |
| `features.py` | the feature extractor: Live and Studio pitch trackers, loudness, brightness, model inputs, training labels |
| `tracker_eval.py`, `nsynth_subset.py` | measures the trackers on voice, guitar and bass notes (NSynth test notes, CC BY 4.0, measuring only) |
| `ddsp.py` | the decoder (GRU + 2 dense) and the differentiable harmonic + noise synth, multi-resolution spectral loss |
| `train.py` | base model on all six devices (instrument embedding), fine-tune on one |
| `cortexfile.py` | the `.cortex` container (also `.cxref` reference bundles) |
| `refsynth.py` | the engine's form in numpy: decoder frame by frame, controls, harmonic bank, noise layer, noise generator |
| `export.py` | writes `models/*.cortex` and `refs/*.cxref`, checks numpy against PyTorch |
| `listen.py` | held-out check and docs/cortex-listen.html |
| `data/presets_used.json` | the exact preset settings the training audio was rendered with (from the page, 15 Dec) |
| `models/` | `base`, `proxima-beam`, `psy-bass` (GRU 128) and their `-light` (GRU 64) versions |
| `refs/` | reference bundles for the engine checks, `export_report.json`, `listen_report.json`, `tracker_report.json` |

## Run it again (about 1.5 hours on 4 cloud CPU cores)

```
python3 -m venv /tmp/cxenv && /tmp/cxenv/bin/pip install -r tools/cortex-lab/requirements.txt
cmake -S native/instruments -B /tmp/binst -DCMAKE_BUILD_TYPE=Release && cmake --build /tmp/binst --target al_instruments -j4
g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc \
    -Inative/third_party/llvm-libc/include -Inative/engine/core tools/cortex-lab/render_dev.cpp \
    /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/render_dev -lpthread
node tools/native-lab/api_inst_presets_dump.js /tmp/presets.json        # the page's presets
cd tools/cortex-lab
/tmp/cxenv/bin/python make_data.py /tmp/presets.json /tmp/render_dev 4   # 4 minutes per device, about 1 minute
/tmp/cxenv/bin/python train.py base --hidden 128 --steps 6000 --threads 2 --out base128.pt
/tmp/cxenv/bin/python train.py base --hidden 64 --steps 6000 --threads 2 --seed 2 --out base64.pt
/tmp/cxenv/bin/python train.py tune --init base128.pt --inst beam --steps 1500 --out beam128.pt   # and psyb, and the 64s
/tmp/cxenv/bin/python export.py
/tmp/cxenv/bin/python listen.py /tmp/presets.json /tmp/render_dev
# tracker numbers: nsynth_subset.py on mteb/nsynth-mini (test split, Hugging Face), then tracker_eval.py
```

Work files (renders, datasets, checkpoints) go to `$CX_WORK` (default `/tmp/cortex-work`), never into the repository.

## Rules kept (Block P, lab part)

Nothing here runs in the app or while a song plays. The engine stages carry the real-time rules: no allocation, lock or file
access on the audio thread, CPU per voice measured. The Train helper (CX-L3) pauses on Play.
