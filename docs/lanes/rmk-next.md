# RMK (song remake in the native app) cheat sheet
- Plan/report: https://claude.ai/artifact/VdQGPs6XMdE9XTTxzATP8S (stages 1-5). Stage 1 + 2 built 19 Dec (this PR).
- Page: tools/edits/rmk/rmk_block.js inserted after the AudioLab bridge by rmk_edit.py (re-runnable). AudioLab.renderNative / pullNative / freeNative / nativeStart / nativeInfo.
- Python: tools/remake/native.py (NativeLab), songmap.py, examples/fractals_drop/remake.py. Set-up lines in tools/remake/README.md.
- Per-track native render = other tracks muted for the render (nbBounce renders the mix only).
- Limits: nbBounce falls back to web for tempo maps; per-16th transcription is rough on leads with effects.
- Next: stage 3 preset matching (render preset bank natively, fingerprint vs stem), better lead transcription (MuScriptor/YourMT3+), Mac check of one remake export.
- Remake 2 (19 Dec, task RMK3): examples/fractals_drop/remake2.py, by docs/remake/method.md. listen.py 66.7 (remake 1: 4). Kick from measured pitch/level curves (Kick designer pc/ac), Psy Bass A1 two notes a beat, hats/clap fitted per window, followers for the rest, hats' level per bar, master EQ + limiter <= 3 dB. Files /mnt/project-files/remake/fractals-drop-v2/.
- Gotchas: clip env "vol" on an instrument clip did not change the native render (use note velocity); zhat velocity scales level; the env vol scale is 0.75 = 0 dB, dB = 40 log10(v/0.75); json turns int keys to str.
- Next for the score: the 300-2000 Hz pattern (song's rolling mid layer), low_groove 0.73 (bass gaps and attack), crest 8.3 vs 7.6.
