# RMK (song remake in the native app) cheat sheet
- Plan/report: https://claude.ai/artifact/VdQGPs6XMdE9XTTxzATP8S (stages 1-5). Stage 1 + 2 built 19 Dec (this PR).
- Page: tools/edits/rmk/rmk_block.js inserted after the AudioLab bridge by rmk_edit.py (re-runnable). AudioLab.renderNative / pullNative / freeNative / nativeStart / nativeInfo.
- Python: tools/remake/native.py (NativeLab), songmap.py, examples/fractals_drop/remake.py. Set-up lines in tools/remake/README.md.
- Per-track native render = other tracks muted for the render (nbBounce renders the mix only).
- Limits: nbBounce falls back to web for tempo maps; per-16th transcription is rough on leads with effects.
- Next: stage 3 preset matching (render preset bank natively, fingerprint vs stem), better lead transcription (MuScriptor/YourMT3+), Mac check of one remake export.
