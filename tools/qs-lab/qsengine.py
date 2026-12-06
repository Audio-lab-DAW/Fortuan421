# Task QS1 run 4: Quasar through the REAL engine (lane QS2's native/instruments/quasar.cpp), from Python.
# build() compiles the engine's instruments (cmake, about 40 s the first time) and tools/qs-lab/qsrender.cpp into a
# scratch folder (QS_BUILD or /tmp/qs-build; nothing is written into native/). render() plays notes and returns the audio.
import json, os, subprocess, tempfile, wave
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..', '..')
BUILD = os.environ.get('QS_BUILD', '/tmp/qs-build')
SR = 44100


def build():
    exe = os.path.join(BUILD, 'qsrender')
    src = [os.path.join(HERE, 'qsrender.cpp'), os.path.join(ROOT, 'native', 'instruments', 'quasar.cpp')]
    if os.path.exists(exe) and all(os.path.getmtime(exe) > os.path.getmtime(s) for s in src):
        return exe
    bi = os.path.join(BUILD, 'bi'); os.makedirs(bi, exist_ok=True); nat = os.path.join(ROOT, 'native')
    subprocess.run(['cmake', '-S', os.path.join(nat, 'instruments'), '-B', bi], check=True, capture_output=True)
    subprocess.run(['cmake', '--build', bi, '-j4', '--target', 'quasar_check'], check=True, capture_output=True)
    objs = [os.path.join(bi, 'CMakeFiles', 'al_instruments.dir', f) for f in os.listdir(os.path.join(bi, 'CMakeFiles', 'al_instruments.dir')) if f.endswith('.o')]
    subprocess.run(['g++', '-O2', '-std=c++17', '-I', os.path.join(nat, 'third_party', 'llvm-libc'), '-I', os.path.join(nat, 'third_party', 'llvm-libc', 'include'),
                    '-DLIBC_NAMESPACE=__llvm_libc_al', src[0]] + objs + ['-o', exe], check=True)
    return exe


def build_alt():
    """The engine with the two changes of docs/quasar-dsp.md 15 tried out (a copy in the scratch folder, native/ is not touched):
    the note opens the hole as an attack (trigger(b, false): 0.5 ms instead of 4 to 8 ms) and the voice's fade-in is 0.36 ms
    instead of 2 ms. Returns the folder to give to render_many(..., build=...) or to QS_BUILD_ALT."""
    build(); alt = os.path.join(BUILD, 'alt'); exe = os.path.join(alt, 'qsrender'); nat = os.path.join(ROOT, 'native')
    src = os.path.join(nat, 'instruments', 'quasar.cpp')
    if os.path.exists(exe) and os.path.getmtime(exe) > max(os.path.getmtime(src), os.path.getmtime(os.path.join(HERE, 'qsrender.cpp'))):
        return alt
    os.makedirs(alt, exist_ok=True); s = open(src).read()
    for a_, b_ in (('hole_->trigger(b, true)', 'hole_->trigger(b, false)'), ('(t + 1) / (0.002 * sr)', '(t + 1) / (0.00036 * sr)')):
        assert a_ in s, 'quasar.cpp changed: ' + a_
        s = s.replace(a_, b_)
    open(os.path.join(alt, 'quasar_alt.cpp'), 'w').write(s)
    inc = ['-I', os.path.join(nat, 'instruments'), '-I', os.path.join(nat, 'third_party', 'llvm-libc'), '-I', os.path.join(nat, 'third_party', 'llvm-libc', 'include'), '-DLIBC_NAMESPACE=__llvm_libc_al']
    subprocess.run(['g++', '-O2', '-std=c++17', '-ffp-contract=off'] + inc + ['-c', os.path.join(alt, 'quasar_alt.cpp'), '-o', os.path.join(alt, 'quasar_alt.o')], check=True)
    od = os.path.join(BUILD, 'bi', 'CMakeFiles', 'al_instruments.dir')
    objs = [os.path.join(od, f) for f in os.listdir(od) if f.endswith('.o') and not f.startswith('quasar')]
    subprocess.run(['g++', '-O2', '-std=c++17'] + inc + [os.path.join(HERE, 'qsrender.cpp')] + objs + [os.path.join(alt, 'quasar_alt.o'), '-o', exe], check=True)
    return alt


def read_wav(path):             # 32 bit float stereo, as qsrender writes it
    with open(path, 'rb') as f:
        b = f.read()
    return np.frombuffer(b[44:], dtype='<f4').reshape(-1, 2).astype(float)


def render_many(jobs, sr=SR, build_dir=None):
    """jobs: list of (params dict, notes, seconds); notes = [(t, dur, midi pitch[, velocity]), ...], dur 0 = held for ever.
    Returns a list of (audio (n, 2), info text)."""
    exe = os.path.join(build_dir, 'qsrender') if build_dir else build(); out = []
    with tempfile.TemporaryDirectory() as d:
        with open(os.path.join(d, 'jobs.txt'), 'w') as f:
            for i, (P, notes, secs) in enumerate(jobs):
                ns = ','.join('%.5f:%.5f:%d:%.3f' % (n[0], n[1], n[2], n[3] if len(n) > 3 else 0.9) for n in notes)
                f.write('%s\t%.4f\t%s\t%s\n' % (os.path.join(d, '%d.wav' % i), secs, ns, json.dumps(P)))
        r = subprocess.run([exe, os.path.join(d, 'jobs.txt'), str(sr)], capture_output=True, text=True)
        lines = [l for l in r.stdout.splitlines() if l.strip()]
        for i in range(len(jobs)):
            out.append((read_wav(os.path.join(d, '%d.wav' % i)), lines[i].split('\t', 1)[1] if i < len(lines) else '?'))
    return out


def render(P, notes, secs, sr=SR, build_dir=None):
    return render_many([(P, notes, secs)], sr, build_dir)[0][0]


def midi(f):
    return int(round(69 + 12 * np.log2(f / 440.0)))


def hz(m):
    return 440.0 * 2.0 ** ((m - 69) / 12.0)


def pitch_track(y, sr=SR, win=0.03, hop=0.005, fmin=20.0, fmax=6000.0):
    """The strongest spectral peak of the middle signal over time (parabolic interpolation). Returns times, Hz, level dB."""
    m = y.mean(axis=1); n = int(win * sr); h = int(hop * sr); nf = 1 << int(np.ceil(np.log2(n * 8)))
    w = np.hanning(n); T = []; F = []; L = []
    k0 = int(fmin * nf / sr); k1 = int(fmax * nf / sr)
    for i in range(0, len(m) - n, h):
        s = np.abs(np.fft.rfft(m[i:i + n] * w, nf)); k = k0 + int(np.argmax(s[k0:k1]))
        a, b, c = s[k - 1], s[k], s[k + 1]; d = 0.5 * (a - c) / (a - 2 * b + c + 1e-20)
        T.append((i + n / 2) / sr); F.append((k + d) * sr / nf); L.append(20 * np.log10(b / (n / 4) + 1e-12))
    return np.array(T), np.array(F), np.array(L)


def stats(y, sr=SR):
    pk = np.max(np.abs(y)) + 1e-12; e = np.sqrt(np.mean(y ** 2, axis=1))
    w = int(0.4 * sr); c = np.cumsum(np.concatenate([[0], e ** 2])); best = np.max(c[w:] - c[:-w]) / w if len(e) > w else np.mean(e ** 2)
    idx = np.nonzero(np.max(np.abs(y), axis=1) > pk * 1e-3)[0]
    sp = np.abs(np.fft.rfft(y.mean(axis=1))); fr = np.fft.rfftfreq(len(y), 1 / sr)
    mid = y.mean(axis=1); side = 0.5 * (y[:, 0] - y[:, 1])
    return dict(peak_db=round(20 * np.log10(pk), 1), rms_db=round(10 * np.log10(best + 1e-18), 1), ends_s=round((idx[-1] if len(idx) else 0) / sr, 2),
                centroid_hz=round(float(np.sum(sp * fr) / (np.sum(sp) + 1e-12))), width=round(float(np.sqrt(np.mean(side ** 2)) / (np.sqrt(np.mean(mid ** 2)) + 1e-12)), 2))
