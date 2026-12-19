"""Split a section into its repeating loop and everything else, without stems (task RMK2, 19 Dec 2026).

Dance music repeats: in the Fractals drop every bar correlates 0.9 or more with the median bar. So the median bar
(per frequency, over all bars of the section) IS the loop (kick, bass, hats, claps), and what is left over in a bar
is what was added there (leads, effects, fills, voices) or taken away (breaks). This is REPET (Rafii and Pardo, 2013)
with the period given by the beat grid instead of estimated.

    from loopsplit import loop_split
    S = loop_split(x, sr, bpm, bars_per_loop=1)
    S["loop"]        (2, n) audio of the repeating part       -> fit kick, bass, hats on this, it is clean
    S["rest"]        (2, n) audio of what does not repeat     -> leads, effects, fills live here
    S["sameness"]    per bar, correlation with the median bar (a low number marks a break or a fill)
    S["rest_db"]     per bar, level of the non-repeating part against the loop (dB)
    S["one_bar"]     (2, bar) the median loop as audio, one period (phase from the bar closest to the median)
"""
import numpy as np, librosa


def loop_split(x, sr, bpm, bars_per_loop=1, n_fft=2048, per_bar=256):
    x = np.atleast_2d(x)
    bar = 60 / bpm * 4 * sr * bars_per_loop
    hop = bar / per_bar
    nb = int(x.shape[1] / bar)
    n = int(nb * bar)
    out = {"loop": np.zeros((x.shape[0], n), np.float32), "rest": np.zeros((x.shape[0], n), np.float32)}
    idx = np.round(np.arange(nb * per_bar) * hop).astype(int)
    win = np.hanning(n_fft).astype(np.float32)
    same = None
    for c in range(x.shape[0]):
        xp = np.pad(x[c, :n], (n_fft // 2, n_fft))
        Z = np.stack([np.fft.rfft(xp[i:i + n_fft] * win) for i in idx], 1)          # (bins, nb*per_bar)
        M = np.abs(Z).reshape(-1, nb, per_bar)
        med = np.median(M, 1, keepdims=True)
        mask = np.minimum(med, M) / (M + 1e-9)                                       # the share of each cell that repeats
        if same is None:
            L = np.log(M + 1e-4); Lm = np.log(med[:, 0] + 1e-4)
            same = [float(np.corrcoef(L[:, i].ravel(), Lm.ravel())[0, 1]) for i in range(nb)]
        for key, m in (("loop", mask), ("rest", 1 - mask)):
            Y = Z * m.reshape(Z.shape)
            y = np.zeros(len(xp)); w = np.zeros(len(xp))
            for j, i in enumerate(idx):
                y[i:i + n_fft] += np.fft.irfft(Y[:, j], n_fft) * win; w[i:i + n_fft] += win * win
            out[key][c] = (y / np.maximum(w, 1e-3))[n_fft // 2:n_fft // 2 + n]
    b = int(round(bar))
    db = lambda v: 10 * np.log10(np.mean(np.square(v)) + 1e-12)
    out["sameness"] = [round(s, 3) for s in same]
    out["rest_db"] = [round(db(out["rest"][:, int(i * bar):int(i * bar) + b]) - db(out["loop"][:, int(i * bar):int(i * bar) + b]), 1) for i in range(nb)]
    k = int(np.argmax(same))
    out["one_bar"] = out["loop"][:, int(k * bar):int(k * bar) + b]
    return out


if __name__ == "__main__":
    import sys, soundfile as sf
    x, sr = sf.read(sys.argv[1], always_2d=True, dtype="float32")
    S = loop_split(x.T, sr, float(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) > 3 else 1)
    stem = sys.argv[1].rsplit(".", 1)[0]
    sf.write(stem + ".loop.wav", S["loop"].T, sr); sf.write(stem + ".rest.wav", S["rest"].T, sr)
    print("sameness per bar", S["sameness"]); print("rest level per bar (dB against the loop)", S["rest_db"])
