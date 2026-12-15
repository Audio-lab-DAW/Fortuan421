# for: task CX-L2 (15 Dec 2026)
# Data sets beyond our own device renders: real instruments for the starter set v2. Each set has a licence row
# (docs/cortex-dsp.md 7.8); a model trained on a set carries that row in its header.
#   python3 sets.py nsynth PATH/train.parquet        -> $CX_WORK/sets/{strings,brass,flute,reed,voice}.npz
#   python3 sets.py folder NAME DIR                  -> $CX_WORK/sets/NAME.npz from a folder of .wav files (Ilja's own
#                                                      recordings: one player, one instrument, monophonic; any rate)
# train2.py / performer.py read them with --set NAME.
import io, json, os, sys, wave
import numpy as np
from common import WORK, V2_SR, FRAME_RATE, resample, read_wav, hz_to_midi

SETS_DIR = os.path.join(WORK, 'sets')

# NSynth (Engel et al. 2017), CC BY 4.0: models trained on it may be shared (also inside an open-source app) with the credit.
NSYNTH_LICENCE = ('Trained on acoustic notes of the NSynth dataset (Engel et al. 2017, Google Magenta), CC BY 4.0, '
                  'https://magenta.tensorflow.org/datasets/nsynth (copy used: Hugging Face mteb/nsynth-mini). Credit kept here.')
NSYNTH = {   # set name -> (NSynth family, shown name, closest starter instrument for the embedding and room to start from)
    'strings': ('string', 'Strings (bowed, NSynth)', 'drone'),
    'brass': ('brass', 'Brass (NSynth)', 'saw'),
    'flute': ('flute', 'Flute (NSynth)', 'talk'),
    'reed': ('reed', 'Reed: sax and clarinet (NSynth)', 'saw'),
    'voice': ('vocal', 'Voice "ah" (NSynth)', 'talk'),
}
SHOWN = {k: v[1] for k, v in NSYNTH.items()}
LIKE = {k: v[2] for k, v in NSYNTH.items()}
BAND = {k: 8000.0 for k in NSYNTH}      # NSynth is 16 kHz audio: nothing above 8 kHz to learn


def save(name, parts, licence, band_hz, shown):
    os.makedirs(SETS_DIR, exist_ok=True)
    kw = {}
    for i, p in enumerate(parts):
        for k, v in p.items():
            kw['%s_%d' % (k, i)] = v
    np.savez(os.path.join(SETS_DIR, name + '.npz'), parts=np.array(len(parts)), meta=np.array(json.dumps(dict(
        licence=licence, band_hz=band_hz, shown=shown))), **kw)
    print(name, len(parts), 'parts', round(sum(len(p['audio48']) for p in parts) / V2_SR / 60, 1), 'min')


def nsynth(parquet):
    import pyarrow.parquet as pq
    from swift_f0 import SwiftF0
    from features import train_features
    sw = SwiftF0(threads=2)
    t = pq.read_table(parquet, columns=['instrument_family_str', 'instrument_source_str', 'pitch', 'velocity', 'audio'])
    rows = t.to_pylist()
    for name, (fam, shown, _) in NSYNTH.items():
        parts = []
        for r in rows:
            if r['instrument_family_str'] != fam or r['instrument_source_str'] != 'acoustic':
                continue
            w = wave.open(io.BytesIO(r['audio']['bytes']))
            x = np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(np.float64) / 32768.0
            sr = w.getframerate()
            if np.abs(x).max() < 1e-3:
                continue
            notes = [[0.0, 3.0, int(r['pitch']), r['velocity'] / 127.0]]     # NSynth: note held 3 s of 4
            x48 = resample(x, sr, V2_SR)
            inp, f0, loud = train_features(x48, V2_SR, sw, notes, sweeps=True)
            parts.append(dict(audio48=x48.astype(np.float32), inputs=inp, f0=f0, loud=loud,
                              notes=np.array(notes, np.float64)))
        save(name, parts, NSYNTH_LICENCE, BAND[name], shown)


def notes_from_labels(f0, loud, gate_db=-55.0, min_s=0.06):
    """Own recordings carry no MIDI: notes = stretches above the gate, split where the pitch moves by more than 0.6 semitone
    for 40 ms; pitch = the median, velocity from the peak level. For the performer only."""
    m = hz_to_midi(np.maximum(f0, 1.0)); on = loud > gate_db
    notes, k, F = [], 0, len(f0)
    while k < F:
        if not on[k]:
            k += 1; continue
        s = k; ref = m[k]
        while k < F and on[k]:
            if abs(m[k] - ref) > 0.6 and k + 10 < F and np.all(np.abs(m[k:k + 10] - ref) > 0.6):
                break
            k += 1
        if (k - s) / FRAME_RATE >= min_s:
            p = int(round(np.median(m[s:k]))); v = float(np.clip((loud[s:k].max() + 60) / 55, 0.1, 1))
            notes.append([s / FRAME_RATE, (k - s) / FRAME_RATE, p, v])
    return notes


def folder(name, d):
    from swift_f0 import SwiftF0
    from features import train_features
    sw = SwiftF0(threads=2)
    parts = []
    for fn in sorted(os.listdir(d)):
        if not fn.lower().endswith('.wav'):
            continue
        x, sr = read_wav(os.path.join(d, fn))
        if np.abs(x).max() > 0.99:
            x = x * (0.9 / np.abs(x).max())
        x48 = resample(x, sr, V2_SR)
        inp, f0, loud = train_features(x48, V2_SR, sw, None, sweeps=True)
        parts.append(dict(audio48=x48.astype(np.float32), inputs=inp, f0=f0, loud=loud,
                          notes=np.array(notes_from_labels(f0, loud), np.float64).reshape(-1, 4)))
    save(name, parts, 'Own recordings (the app\'s owner): free to share with the app', min(V2_SR / 2 * 0.833, 20000.0), name)


def meta(name):
    z = np.load(os.path.join(SETS_DIR, name + '.npz'))
    return json.loads(str(z['meta']))


def load(name):
    """for train2.py: [(0, audio48, inputs, f0, loud)]"""
    z = np.load(os.path.join(SETS_DIR, name + '.npz'))
    return [(0, z['audio48_%d' % i], z['inputs_%d' % i], z['f0_%d' % i], z['loud_%d' % i]) for i in range(int(z['parts']))]


def load_performer(name):
    """for performer.py: [(X, cents, loud)], the notes of each part joined into one stream"""
    from performer import note_inputs, targets, CENTS_SCALE
    z = np.load(os.path.join(SETS_DIR, name + '.npz'))
    out = []
    for i in range(int(z['parts'])):
        f0 = z['f0_%d' % i]; loud = z['loud_%d' % i]; notes = z['notes_%d' % i].tolist()
        if len(f0) < 520:
            pad = 520 - len(f0)
            f0 = np.concatenate([f0, np.full(pad, f0[-1])]); loud = np.concatenate([loud, np.full(pad, -100.0)])
        X, pitch = note_inputs(notes, len(f0))
        c, l = targets(f0, loud, pitch)
        if name in NSYNTH:   # CX-L2b: NSynth notes are held at one pitch by design, so anything past 2 semitones is a label
            c = np.clip(c, -200 / CENTS_SCALE, 200 / CENTS_SCALE)   # error at the attack (in real cents it became a 2-octave swoop)
        out.append((X, c, l))
    return out


if __name__ == '__main__':
    if sys.argv[1] == 'nsynth':
        nsynth(sys.argv[2])
    elif sys.argv[1] == 'folder':
        folder(sys.argv[2], sys.argv[3])
