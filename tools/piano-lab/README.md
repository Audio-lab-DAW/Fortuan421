# Piano lab: how `piano.pnm` is made

`piano.pnm` holds the three measured pianos and the mechanical noises that `native/instruments/piano.cpp` plays
(read by `piano_model.h`, compiled in by `native/instruments/CMakeLists.txt`). The recordings themselves are not in the repository.

Sources (credits in `NOTICE.md`):
- Salamander Grand Piano V3 (Yamaha C5), Alexander Holm, CC BY 3.0: the studio grand, and all key, damper and pedal noises.
- Versilian Community Sample Library (VCSL), CC0: Steinway B (concert grand) and Knight upright.

Steps, in an empty working folder (Python 3 with numpy, scipy, soundfile):

    export SALAMANDER=<folder with Samples/> VCSL=<folder with Chordophones/>
    python3 tools/piano-lab/run.py          # every Yamaha note: partials, decays, strengths; writes sal/
    python3 tools/piano-lab/run2.py st      # the Steinway; writes st/
    python3 tools/piano-lab/run2.py kn      # the upright; writes kn/
    python3 tools/piano-lab/pack.py piano.pnm

Then copy `piano.pnm` here and run `piano_check`, `inst_check pno` and `rest_check pno`.
