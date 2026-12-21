# Repair devices and spectral editing of audio clips (task NGP, worker spectral)

Native port of the page's task CDR (tools/edits/cdr/). Code: `native/app/spectral/`. Test: `fortuan_native_spectral_test --out DIR`.

## Where
- `dsp.{h,cpp}`: radix-2 FFT, Hann, one STFT pass with per-bin gains for every channel (`stftGains`), spectrogram, tone and RMS meters.
- `repair.{h,cpp}`: De-click (second-difference detector, LPC fill from both sides), De-hum (50 / 60 Hz found by itself, peaking cuts
  on the fundamental and harmonics, run forwards and backwards), De-noise (spectral gate on a 64-band noise print, learned from a
  selection or found in the quietest tenth of the clip), De-reverb (late-tail estimate from the power 50 ms ago), De-ess (band level above
  `f` over a threshold). Data `c.cd.sp.rp = {click,hum,noise,verb,ess}: {on, ab, amt, p}`; parameter names and defaults are the page's
  (`amt` 0..1 wet is a native extra). Stage: `repairStage(Chans&, sr, sp)` (order 50).
- `edits.{h,cpp}`: edits in `c.cd.sp.edits` as the page keeps them (`op` att | erase | heal, `k` box | harm | brush | lasso, times in beats of
  the clip's audio, Hz); a time-only or band-only selection is a box. Delete = att by the depth (60 dB = erase), Extract (selection only,
  whole length or trimmed), Heal (gain toward the level just before / after), Hear (`renderSelection`, trimmed with 5 ms fades).
  `sp.eab` = hear without the edits, `sp.n` = FFT size. Stage: `spectralStage(Chans&, sr, sp, samplesPerBeat)` (order 55).
- `view.{h,cpp}`: the Spectrum window (spectrogram on a log axis, zoom with the wheel or − / + / Fit, tools Time, Frequency, Box,
  Harmonics, Brush, buttons Hear / Delete / Extract / Heal, Depth, the edits list with on / off and delete, the repair panel with the
  five devices and Learn noise). Commands `audio.spectral`, `audio.spectralDelete`, `audio.spectralExtract`, `audio.spectralHeal`.
- `song_model.cpp`: `SpectralModel` over song::Song and the arrangement's selection; `install()` is the one call in app_core.cpp.

## Not done yet
- The render-once pipeline: `native/app/clipfx/pipeline.h` was not on main when this merged, so the two stages are not registered.
  The clipfx worker wires `registerStage(50, repairStage)` and `registerStage(55, spectralStage)` when they rebase.
- Extract writes a WAV (temp folder `fortuan-spectral/`) and says so; putting it on a new audio track below needs a song-layer call that
  adds an audio buffer. Hear renders the selection to `preview.wav`; playing it needs an engine preview call.
- The page's Wave | Notes | Spectrum switch inside the piano roll: here it is its own window. No lasso tool in the UI (the data is read),
  no moving of edit shapes by drag, no "Hear the noise only" button (`p.dl` is honoured).

## Parity ids
`command:audio.spectral`, `command:audio.spectralDelete`, `command:audio.spectralExtract`, `command:audio.spectralHeal`.
