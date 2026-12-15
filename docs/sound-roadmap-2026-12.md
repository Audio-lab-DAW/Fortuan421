# Sound roadmap: physical models, learned models, neural model (the user, 8 December 2026)

The user: "I first would like to build a model synthesis, waveguide, mass spring grid, and dispersion. We can try learned reverb networks as well after that, together with DDSP. And that's going to be separate. ... And together we also, at the end, will build a neural audio model."

**Changed 8 Dec (the user): "let's try actually DDSP to build that on its own first. So let's focus just on that."** Cortex (DDSP) comes first, on its own; the physical family and the learned reverb follow.

| Phase | What | Status | Contract |
|---|---|---|---|
| 0 | **Cortex** (DDSP: audio in and MIDI, mixed with a learned wavetable, neural waveshaping and a physical body; ships models and trains new ones in the app) | designed 8 to 9 Dec; lanes CX1 to CX3 | docs/cortex-device.md, build plan docs/cortex-plan.md |
| 1 | **Physical family**: Prism (dispersion), Resonant Matter (modal), Filament (waveguide), Lattice (mass-spring grid) | designed 8 Dec; lanes PHY1 to PHY3 | docs/physical-devices.md |
| 2 | **Learned models**, a separate project: learned reverb networks (FDN rooms trained to match real spaces) and DDSP (a small network plays a harmonic + noise synth: sing or hum, hear an instrument) | after phase 1; not designed yet | to write: docs/learned-devices.md |
| 3 | **Neural audio model**, built together with the user at the end (a RAVE-style model: sound in, rebuilt as what it learned) | last | to write |

## What phase 2 needs before design (notes, not decisions)
- Training happens offline in Python (PyTorch), on this Mac or in the cloud; only the result ships.
- Learned reverb: the trained FDN is ordinary DSP (delay lengths, matrix, filters), so it runs in 421Thalamus with no model library. Needs room impulse responses we may use (recorded ourselves, or openly licensed sets; licences checked).
- DDSP: needs a small model inference in 421Thalamus (candidates: RTNeural, ONNX Runtime, Apple's BNNS; a DAFx 2026 benchmark compares them under DAW load) and one trained model per instrument from recordings we own or may use.

## What phase 3 needs (notes)
- The heaviest: a larger model, GPU or Apple Neural Engine for training, real-time inference in 421Thalamus with its latency reported to delay compensation; the user's own recordings as training data is the most interesting choice ("your sound as a model").
