"""Song map (task RMK stage 2): listen to a song and write what a remake needs, bar by bar, on the 16th grid.

    python3 songmap.py song.flac out_dir [--from-bar 145 --bars 48] [--bpm 145]

Steps (each one cached in out_dir, so a second run is quick):
  1. grid     tempo and the first downbeat, from the kick (the sub band's onsets, least squares over the song),
              then moved to the kick's first sample (kick_start; the sub band alone is tens of ms late).
  2. cut      the asked bars (1-based, as the remake will number them) into cut.wav
  3. stems    Demucs htdemucs_6s (drums, bass, other, vocals, guitar, piano); HF_HUB_DISABLE_XET=1 in the cloud
  4. levels   per bar and stem (dB), to see sections, breaks and fills
  5. drums    kick, clap and hat strength per 16th, per bar (bands of the drum stem)
  6. bass     the bass note per 16th (harmonic spectrum over the beat, then per 16th level)
  7. notes    melodic stems (vocals, other, guitar, piano): one salient note per 16th from a harmonic CQT, joined
              into notes when the pitch holds and no new onset comes
  8. key      key from the chroma of the melodic stems and bass (Krumhansl profiles)
Writes songmap.json. Times in the map are in beats from the cut's start; pitches are MIDI numbers.
"""
import json, os, subprocess, sys

import numpy as np
import soundfile as sf
import scipy.signal as ss

STEMS = ["drums", "bass", "other", "vocals", "guitar", "piano"]
MELODIC = ["vocals", "other", "guitar", "piano"]
NAMES = "C C# D D# E F F# G G# A A# B".split()


def mono(x):
    return x.mean(1) if x.ndim == 2 else x


def db(x):
    return float(20 * np.log10(np.sqrt(np.mean(np.square(x))) + 1e-9))


def grid_from_kick(m, sr, bpm_hint=None):
    """Least-squares beat grid from the kick's onsets in the sub band. Returns (seconds per beat, first beat time)."""
    sos = ss.butter(4, [35, 90], "band", fs=sr, output="sos")
    sub = ss.sosfiltfilt(sos, m)
    env = ss.sosfiltfilt(ss.butter(2, 40, fs=sr, output="sos"), np.abs(sub))[::44]
    fs = sr / 44
    d = np.diff(env, prepend=env[0]); d[d < 0] = 0
    pk, _ = ss.find_peaks(d, distance=int(fs * 0.25), height=d.max() * 0.2)
    t = pk / fs
    if bpm_hint is None:   # tempo from the onsets' spacing
        iv = np.diff(t); iv = iv[(iv > 0.3) & (iv < 0.6)]
        bpm_hint = 60 / np.median(iv)
    P = 60 / bpm_hint
    n = np.round((t - t[0]) / P); A = np.vstack([n, np.ones_like(n)]).T
    for _ in range(4):
        c = np.linalg.lstsq(A, t, rcond=None)[0]
        res = t - A @ c; k = np.abs(res) < 0.02
        t, n = t[k], np.round((t[k] - c[1]) / c[0]); A = np.vstack([n, np.ones_like(n)]).T
    P, t0 = c
    bpm = 60 / P
    if abs(bpm - round(bpm)) < 0.3:   # produced songs sit on a whole BPM: keep it and fit only the offset
        P = 60 / round(bpm)
        t0 = float(np.median(t - np.round((t - t0) / P) * P))
    return float(P), float(t0 - np.floor(t0 / P) * P), int(len(t))


def kick_start(m, sr, P, t0, look=0.09):
    """Where the kick really starts, against a grid found from the sub band (task RMK2). The sub band's envelope
    rises tens of ms after the kick's first sample (Fractals: 39 ms), and a grid that late puts every 16th cell
    across two notes. The beats are averaged sample by sample (kick and bass repeat exactly, the rest averages out);
    in that average the kick starts right after the quietest millisecond before the low end comes up.
    Returns the correction in seconds (negative = the kick starts earlier than t0), 0.0 when no clear start is found."""
    nb = int((len(m) / sr - t0) / P) - 1
    a = int(look * sr); L = int(.06 * sr)
    seg = [m[int(round((t0 + k * P) * sr)) - a:int(round((t0 + k * P) * sr)) + L] for k in range(1, nb)]
    seg = [s for s in seg if len(s) == a + L]
    if len(seg) < 16: return 0.0
    rms = np.array([np.sqrt(np.mean(s * s)) for s in seg])
    avg = np.mean([s for s, r in zip(seg, rms) if r > np.median(rms) * .5], 0)   # leave the breaks out
    ms = sr // 1000
    e = np.array([np.abs(avg[i:i + ms]).max() for i in range(0, len(avg) - ms, ms)])
    e = 20 * np.log10(e / e.max() + 1e-9)
    q = int(np.argmin(np.convolve(e, np.ones(3) / 3, "same")[:int(look * 1000) + 10]))   # the gap before the kick
    if e[q] > -18: return 0.0
    on = next((i for i in range(q, len(e)) if e[i] > -8), None)
    return 0.0 if on is None else (on - look * 1000) / 1000.0


def downbeat_phase(m, sr, P, t0):
    """Which of the four beats is the bar's first: the one after which the low end most often comes back after a gap
    (breaks end on a downbeat); falls back to 0."""
    sos = ss.butter(4, [35, 90], "band", fs=sr, output="sos")
    sub = ss.sosfiltfilt(sos, m)
    nb = int((len(m) / sr - t0) / P)
    lv = np.array([db(sub[int((t0 + i * P) * sr):int((t0 + (i + 1) * P) * sr)]) for i in range(nb)])
    score = np.zeros(4)
    for i in range(1, nb):
        if lv[i] - lv[i - 1] > 12:
            score[i % 4] += 1
    return int(np.argmax(score)) if score.max() > 0 else 0


def harm_cqt(x, sr, hop=256):
    import librosa
    C = np.abs(librosa.cqt(x, sr=sr, hop_length=hop, fmin=librosa.note_to_hz("C2"), n_bins=72, bins_per_octave=12))
    S = C.copy(); S[:-12] += .6 * C[12:]; S[:-19] += .4 * C[19:]; S[:-24] += .3 * C[24:]
    return C, S


def notes_16(x, sr, P, nbars, floor_db=-28, lo_midi=36):
    """One salient pitch per 16th; joined into notes. Returns [[beat, len_beats, midi, vel]]."""
    import librosa
    hop = 256
    C, S = harm_cqt(x, sr, hop)
    on = librosa.onset.onset_strength(y=x, sr=sr, hop_length=hop)
    fr = lambda t: int(t * sr / hop)
    s16 = P / 4
    cells = []
    for i in range(nbars * 16):
        a, e = fr(i * s16 + 0.008), max(fr(i * s16 + 0.008) + 1, fr((i + .9) * s16))
        if e > C.shape[1]: break
        v = S[:, a:e].mean(1); k = int(np.argmax(v))
        lv = 20 * np.log10(C[:, a:e].mean(1).max() + 1e-9)
        o = float(on[max(0, a - 2):a + 3].max()) if a < len(on) else 0
        cells.append((lo_midi + k, lv, o))
    if not cells: return []
    top = max(c[1] for c in cells)
    onmed = np.median([c[2] for c in cells]) + 1e-9
    out = []
    for i, (p, lv, o) in enumerate(cells):
        if lv < max(floor_db, top - 30):
            continue
        prev = out[-1] if out else None
        if prev and prev[2] == p and abs(prev[0] + prev[1] - i * .25) < 1e-6 and o < 1.5 * onmed:
            prev[1] += .25; continue
        out.append([i * .25, .25, int(p), round(float(np.clip((lv - top + 30) / 30, .2, 1)), 2)])
    return out


def bass_16(x, sr, P, nbars):
    """The bass note per 16th: the beat's spectrum (good pitch resolution) names the note, each 16th's level says
    whether it plays. Returns [[beat, len, midi, vel]]."""
    s16 = P / 4; out = []
    lv_all = [db(x[int(i * s16 * sr):int((i + 1) * s16 * sr)]) for i in range(nbars * 16)]
    top = max(lv_all)
    for beat in range(nbars * 4):
        seg = x[int(beat * P * sr):int((beat + 1) * P * sr)]
        if len(seg) < 1024 or db(seg) < top - 30: continue
        X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), n=1 << 17)); f = np.fft.rfftfreq(1 << 17, 1 / sr)
        cand = np.arange(28, 60)   # E1..B3
        hz = 440 * 2 ** ((cand - 69) / 12)
        sal = [sum(X[np.argmin(np.abs(f - h * k))] / k for k in (1, 2, 3, 4)) for h in hz]
        p = int(cand[int(np.argmax(sal))])
        for s in range(4):
            i = beat * 4 + s
            if lv_all[i] > top - 14:
                out.append([i * .25, .2, p, round(float(np.clip((lv_all[i] - top + 14) / 14, .3, 1)), 2)])
    return out


def drum_grid(x, sr, P, nbars):
    s16 = P / 4
    bands = {"kick": (35, 110), "clap": (1000, 3500), "hat": (7000, 16000)}
    res = {}
    for nm, (lo, hi) in bands.items():
        z = ss.sosfiltfilt(ss.butter(4, [lo, hi], "band", fs=sr, output="sos"), x)
        res[nm] = [[round(db(z[int((b * 16 + s) * s16 * sr):int(((b * 16 + s) + .5) * s16 * sr)]), 1) for s in range(16)] for b in range(nbars)]
    return res


def key_of(chroma):
    maj = np.array([6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88])
    mnr = np.array([6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17])
    best = (-9, "")
    for r in range(12):
        for prof, nm in ((maj, "major"), (mnr, "minor")):
            c = np.corrcoef(np.roll(prof, r), chroma)[0, 1]
            if c > best[0]: best = (c, NAMES[r] + " " + nm)
    return best[1], round(float(best[0]), 2)


def main():
    import argparse, librosa
    ap = argparse.ArgumentParser()
    ap.add_argument("song"); ap.add_argument("out")
    ap.add_argument("--from-bar", type=int, default=1); ap.add_argument("--bars", type=int, default=0)
    ap.add_argument("--bpm", type=float, default=None)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    full = os.path.join(a.out, "full.wav")
    if not os.path.exists(full):
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", a.song, "-ar", "44100", full], check=True)
    y, sr = sf.read(full); m = mono(y)
    P, t0, nk = grid_from_kick(m, sr, a.bpm)
    ks = kick_start(m, sr, P, t0)
    if ks: print(f"grid moved {ks * 1000:+.0f} ms to the kick's first sample")
    ph = downbeat_phase(m, sr, P, t0)
    bar0 = t0 + ph * P + ks   # first downbeat (can be a few ms before the file's start; bar numbers stay)
    print(f"grid: {60 / P:.3f} BPM, first downbeat {bar0:.3f} s ({nk} kicks fitted)")
    nb_total = int((len(m) / sr - bar0) / (4 * P))
    fb = a.from_bar; nbars = a.bars or nb_total - fb + 1
    s = bar0 + (fb - 1) * 4 * P; e = s + nbars * 4 * P
    cut = os.path.join(a.out, "cut.wav")
    sf.write(cut, y[max(0, int(round(s * sr))):int(round(e * sr))], sr, subtype="FLOAT")
    sdir = os.path.join(a.out, "stems", "htdemucs_6s", "cut")
    if not os.path.exists(os.path.join(sdir, "drums.wav")):
        subprocess.run([sys.executable, "-m", "demucs", "-n", "htdemucs_6s", "-o", os.path.join(a.out, "stems"), cut], check=True,
                       env=dict(os.environ, HF_HUB_DISABLE_XET="1"))
    st = {k: mono(sf.read(os.path.join(sdir, k + ".wav"))[0]) for k in STEMS}
    levels = {k: [round(db(v[int(b * 4 * P * sr):int((b + 1) * 4 * P * sr)]), 1) for b in range(nbars)] for k, v in st.items()}
    drums = drum_grid(st["drums"], sr, P, nbars)
    bass = bass_16(st["bass"], sr, P, nbars)
    notes = {k: notes_16(st[k], sr, P, nbars) for k in MELODIC if max(levels[k]) > -40}
    ch = np.zeros(12)
    for k in MELODIC + ["bass"]:
        if max(levels[k]) > -40: ch += librosa.feature.chroma_cqt(y=st[k], sr=sr).mean(1)
    key = key_of(ch / ch.sum())
    M = {"song": os.path.basename(a.song), "bpm": round(60 / P, 4), "spb": P, "first_downbeat_s": bar0, "from_bar": fb, "bars": nbars,
         "start_s": s, "end_s": e, "key": key, "levels_db": levels, "drums_db": drums, "bass": bass, "notes": notes,
         "stems_dir": sdir, "cut": cut}
    json.dump(M, open(os.path.join(a.out, "songmap.json"), "w"))
    print(f"bars {fb}-{fb + nbars - 1} ({s:.1f}-{e:.1f} s), key {key[0]} ({key[1]}), bass notes {len(bass)}, "
          + ", ".join(f"{k} {len(v)} notes" for k, v in notes.items()))


if __name__ == "__main__":
    main()
