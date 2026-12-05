# The script language of script devices (task XT-EX6, v0.690)

A device file (`.audiolabdevice`) may carry `"script": "<text>"` instead of blocks, or a plain `.alscript` text file can be imported (My devices > Import wraps it).

```
name Soft clip and tone
param drive 0..30 = 12 dB
param tone 200..12000 = 4000 Hz log
init:      // once
  lp0 = 0;
block:     // once per 128 samples
  g = db(drive);
sample:    // every sample
  out0 = tanh(in0 * g); out1 = tanh(in1 * g);
```

- Values: numbers and variables (kept between samples). Operators `+ - * / %`, comparisons, `&& || !`, `if (...) {...} else {...}`, `loop (N) {...}` with N written out (1 to 64, nested 3 deep), `mem[i]` delay memory of 131,072 slots.
- Given: `in0 in1 out0 out1 sr pi`, knobs by name (read only). Functions: sin cos tan tanh atan abs sqrt exp log floor ceil round sign min max pow clamp blend db noise.
- Not in the language: strings, objects, function definitions, `while`, any outside name. `fetch`, `window`, `this`, templates and arrow functions do not compile.
- Limits: at most 16 knobs, 256 variables, 20,000 characters, 2,000 steps per sample (above: refused before it runs).
- Test run: one second of test sound in a Worker (killed after 4 s); refused above 25% of one core.
- Live: 6 blocks over 1.5 times a block's duration and the script is bypassed (Reset safety tries again). Bad numbers clear its memory. All sound passes the safety stage (EX5).
- Display: the device's display shows three bars: Steps (work per sample, known in advance), Test (the test run) and Live (measured on the audio thread; `~` means a coarse clock).
Code: block "SCRIPT DEVICES: EFFECTS" in index.html (`xtSc*`, `XT_SC`, `XT_HOOKS.scripts`); test tools/ui-tests/taskXT_EX6.py.

## Instruments (task XT-EX10)

The same language makes instruments: notes in, voices out. A file with `"kind": "instrument"` and a script that says `kind instrument` appears in the instrument browser under "My instruments".

```
name Soft bell
kind instrument
voices 8          // 1 to 16, the most that sound at once (the oldest fades out in 10 ms)
tail 2            // seconds a voice goes on after the key is up (0.01 to 8)
param bright 0..8 = 3
note:             // a key goes down: this voice's variables start at 0
  ph = 0;
sample:           // every sample of every sounding voice
  ph = ph + freq / sr;  ph = ph - floor(ph);
  out0 = sin(2 * pi * ph) * exp(-age) * vel;
```

- Given to the script: `freq` (Hz), `pitch` (MIDI note), `vel` (0 to 1.5) in every section; `gate` (1 while the key is down), `age` (seconds since the note started), `rel` (seconds since the key went up, 0 before) in `block:` and `sample:`. They cannot be set. `in0`, `in1` do not exist. Write `out0` (and `out1` for stereo; without it both sides get `out0`).
- Sections: `note:`, `block:` (once per 128 samples and voice), `sample:`. Not `init:`. Variables and `mem[]` belong to one voice; `mem` has 16,384 slots.
- A voice is silent after the key is up plus `tail`; shape your own release with `rel` (the last 10 ms are faded for you).
- Limits: the steps limit counts one voice; the test run plays every voice at once and is refused above 25% of one core. Live, 6 blocks over 1.5 times a block's duration switch the instrument off (Reset safety). All sound passes the safety stage (EX5).
- In effect scripts `freq`, `gate`, `age` and the others stay ordinary names.
