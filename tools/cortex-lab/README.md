# Cortex lab (tasks CX-L1, CX-L2, CX-L3, 15 December 2026)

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
| `listen.py` | held-out check of v1 (CX-L1) |
| `ddsp2.py`, `train2.py` | **v2** (CX-L2): 48 kHz, wavetable + shaper + room layers, base warm-started from v1 |
| `performer.py` | **v2**: the performer (MIDI notes to pitch and loudness curves), GRU 64 |
| `sets.py` | **v2**: real-instrument sets (NSynth, CC BY 4.0) and Ilja's own recordings (`folder`) |
| `lownotes_eval.py` | **v2**: measures Live's Low notes switch on low material |
| `export2.py`, `listen2.py` | **v2**: models/v2, refs/v2, and docs/cortex-listen.html |
| `cortex_train.py` | **CX-L3**: the Train page's helper (frozen by .github/workflows/cortex-train.yml, started by native/app/ai/train.cpp) |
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

## v2 (CX-L2), after the v1 steps above (about 4 hours on 4 cloud CPU cores)

```
cd tools/cortex-lab   # make_data.py now also keeps the 48 kHz audio and uses the sweep labels (CX_LABELS=v1 for the old ones)
/tmp/cxenv/bin/python make_data.py /tmp/presets.json /tmp/render_dev 4
/tmp/cxenv/bin/python sets.py nsynth PATH/train-00000-of-00001.parquet     # Hugging Face mteb/nsynth-mini, train split
/tmp/cxenv/bin/python train2.py base --hidden 128 --init-v1 models/base.cortex --steps 3000 --out base128v2.pt
/tmp/cxenv/bin/python train2.py base --hidden 64 --init-v1 models/base-light.cortex --steps 3000 --seed 2 --out base64v2.pt
/tmp/cxenv/bin/python train2.py tune --init base128v2.pt --inst beam --steps 1500 --out beam128v2.pt          # and psyb, 64
/tmp/cxenv/bin/python train2.py tune --init base128v2.pt --set strings --like drone --band 8000 --steps 700 --out strings128v2.pt
/tmp/cxenv/bin/python performer.py base --steps 4000 --out perf_base.pt
/tmp/cxenv/bin/python performer.py tune --init perf_base.pt --inst beam --steps 1500 --out perf_beam.pt       # and the others
/tmp/cxenv/bin/python export2.py && /tmp/cxenv/bin/python listen2.py /tmp/presets.json /tmp/render_dev
/tmp/cxenv/bin/python lownotes_eval.py PATH/train-00000-of-00001.parquet
```

## v2 long run (CX-L2b), after the v2 steps above (about 6 hours on 4 cloud CPU cores)

```
cd tools/cortex-lab   # 8 minutes per device instead of 4; the CX-L2 models are the starting point (their checkpoints were not kept)
/tmp/cxenv/bin/python make_data.py /tmp/presets.json /tmp/render_dev 8
cp -r models/v2 /tmp/v2-cxl2                                                    # for the comparison below
/tmp/cxenv/bin/python train2.py base --hidden 128 --init-v2 models/v2/base.cortex --steps 6000 --lr 4e-4 --out base128v2.pt
/tmp/cxenv/bin/python train2.py base --hidden 64 --init-v2 models/v2/base-light.cortex --steps 5000 --lr 4e-4 --seed 2 --out base64v2.pt
/tmp/cxenv/bin/python train2.py tune --init base128v2.pt --inst beam --steps 1500 --threads 1 --out beam128v2.pt   # psyb too; 64s
/tmp/cxenv/bin/python train2.py tune --init base128v2.pt --set strings --like drone --band 8000 --steps 600 --threads 1 --out strings128v2.pt
/tmp/cxenv/bin/python performer.py base --steps 6000 --out perf_base.pt          # then the tunes as in the v2 steps
/tmp/cxenv/bin/python export2.py
CX_V2_OLD=/tmp/v2-cxl2 /tmp/cxenv/bin/python listen2.py /tmp/presets.json /tmp/render_dev
CX_V2_OLD=/tmp/v2-cxl2 /tmp/cxenv/bin/python heldout2.py /tmp/presets.json /tmp/render_dev 3
```

The training loss is `train2.train_loss`: the v2 loss, plus the bins under 12 kHz counted twice, plus a band level term (the
lin and log magnitude terms alone left the models 6 to 12 dB quieter than the device). `--low-w 0 --level-w 0` gives back the
CX-L2 loss. The performers learn real cents (CX-L2 learned 1200 x semitones / 100) and say `"cents_v": 2` in their header.

Ilja's own recordings: `sets.py folder cello DIR` then `train2.py tune --set cello --like drone` and `performer.py tune --set cello`
(or the app's Train page, which runs the same through `cortex_train.py`). The `--like` instrument gives the starting embedding
and room (drone for bowed, talk for voice and flute, saw for brass and reeds).

Work files (renders, datasets, checkpoints) go to `$CX_WORK` (default `/tmp/cortex-work`), never into the repository.

## Rules kept (Block P, lab part)

Nothing here runs in the app or while a song plays. The engine stages carry the real-time rules: no allocation, lock or file
access on the audio thread, CPU per voice measured. The Train helper (CX-L3) pauses on Play.
