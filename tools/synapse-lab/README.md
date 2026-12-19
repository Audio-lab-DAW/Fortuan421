# Synapse lab (task RV-L1)

Our own causal RAVE-style autoencoder (paper: Caillon & Esling 2021, causal BRAVE-style variant). No RAVE/BRAVE code is
copied (they are CC BY-NC) and no third-party weights are used: the training audio is rendered from Fortuan's own devices.
Form and formulas: docs/synapse-dsp.md.

## Rerun (4 cloud cores, CPU only)

    python3 -m venv /tmp/cxenv && /tmp/cxenv/bin/pip install torch numpy   # torch from pypi
    # build tools/cortex-lab render_dev first (see tools/cortex-lab/README.md), then:
    SN_WORK=/tmp/synapse-work /tmp/cxenv/bin/python make_data.py           # 6 min per domain: proxima, quasar, drums
    /tmp/cxenv/bin/python train.py base --size std   --steps N --threads 3 --out base-std.pt
    /tmp/cxenv/bin/python train.py base --size light --steps N --threads 1 --seed 2 --out base-light.pt
    /tmp/cxenv/bin/python train.py tune --size std --init base-std.pt --dom proxima --steps N --out proxima-std.pt   # quasar, drums the same; light from base-light.pt
    /tmp/cxenv/bin/python export.py /tmp/synapse-work/proxima-std.pt proxima "Proxima Centauri" --ref    # writes models/<id>.cortex and refs/<id>.cxref

Then reconfigure native/instruments (CMake compiles the models in) and run `synapse_check` and
`tools/native-lab/rv_synapse_check.py`. Numbers of this release: docs/synapse-dsp.md section 8. This release: base std 8000 steps (3 threads, 0.5 s/step), base Light 4000, fine-tunes 2000 (Light 1500) at 1 thread each in parallel.
