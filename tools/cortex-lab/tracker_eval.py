# for: task CX-L1 (15 Dec 2026)
# Measures the Live and Studio trackers (features.py) against SwiftF0 labels (MIT) on voice, guitar and bass notes.
#   python3 tracker_eval.py NOTES_DIR [OUT.json]     (NOTES_DIR from nsynth_subset.py: *.wav + notes.json)
# Per family:
#   accuracy  frames where SwiftF0 is sure (confidence > 0.9) and agrees with the written note (within 100 cents): share of
#             them where the tracker says voiced and is within 50 cents of SwiftF0 (raw pitch accuracy, RPA)
#   octave    share of those frames off by an octave or two (+-100 cents)
#   cents     median absolute error on the correct frames
#   delay     per note: from the onset (the 10 ms level first reaches 20 dB under the note's peak) to the first frame from
#             which the tracker agrees with SwiftF0 (voiced, within 100 cents: SwiftF0's 64 ms window smooths a wide vibrato) for
#             3 frames in a row; the frame's own 4 ms is
#             included (frame k is reported at k*4 ms). Studio adds its 40 ms look-ahead. SwiftF0 itself is centred (no delay).
import json, os, sys, time
import numpy as np
from common import FEAT_SR, FEAT_HOP, read_wav, resample, midi_to_hz
from features import track_live, track_studio, highpass, loudness_centroid, frame_ends, LAG


def evaluate(notes_dir, modes=None):
    from swift_f0 import SwiftF0
    sw = SwiftF0(threads=2)
    meta = json.load(open(os.path.join(notes_dir, 'notes.json')))
    res = {}
    cost = {'seconds': 0.0}
    for m in meta:
        x, sr = read_wav(os.path.join(notes_dir, m['file']))
        x16 = resample(x, sr, FEAT_SR)
        ends = frame_ends(len(x16)); ft = ends / FEAT_SR
        r = sw.detect(x16.astype(np.float32), FEAT_SR)
        ref = np.interp(ft, r.timestamps, r.pitch_hz); conf = np.interp(ft, r.timestamps, r.confidence)
        nom = float(midi_to_hz(m['midi']))
        sure = (conf > 0.9) & (np.abs(1200 * np.log2(ref / nom)) < 100)
        loud, _ = loudness_centroid(highpass(x16), ends)
        pk = loud.max(); on = np.nonzero(loud > pk - 20)[0]
        on = int(on[0]) if len(on) else 0
        cost['seconds'] += len(x16) / FEAT_SR
        for mode, fn in (modes or (('live', track_live), ('studio', track_studio))):
            t0 = time.time(); tr = fn(x16); cost[mode] = cost.get(mode, 0.0) + time.time() - t0
            c = 1200 * np.log2(np.maximum(tr['f0'], 1e-3) / ref)
            ok = sure & (tr['voiced'] > 0) & (np.abs(c) < 50)
            octv = sure & (tr['voiced'] > 0) & ((np.abs(np.abs(c) - 1200) < 100) | (np.abs(np.abs(c) - 2400) < 100))
            hold = (tr['voiced'] > 0) & (conf > 0.5) & (np.abs(c) < 100)
            d = None
            for k in range(on, len(hold) - 3):
                if hold[k] and hold[k + 1] and hold[k + 2]:
                    d = (k - on) * 1000.0 * FEAT_HOP / FEAT_SR + 4.0 + (LAG * 4.0 if mode == 'studio' else 0.0)
                    break
            fam = m['family'] + ('-synthetic' if m['source'] == 'synthetic' else '')
            e = res.setdefault((fam, mode), dict(n=0, ok=0, oct=0, cents=[], delay=[], miss=0, notes=0, hz=[]))
            e['n'] += int(sure.sum()); e['ok'] += int(ok.sum()); e['oct'] += int(octv.sum())
            e['cents'] += list(np.abs(c[ok])); e['notes'] += 1
            e.setdefault('per_note', []).append(dict(hz=nom, ok=int(ok.sum()), n=int(sure.sum()), oct=int(octv.sum()), delay=d))
            if d is None:
                e['miss'] += 1
            else:
                e['delay'].append(d); e['hz'].append(nom)
    out = {}
    for (fam, mode), e in sorted(res.items()):
        dl = np.array(e['delay']); hz = np.array(e['hz'])
        out['%s/%s' % (fam, mode)] = dict(
            notes=e['notes'], frames=e['n'], accuracy=round(100.0 * e['ok'] / max(e['n'], 1), 2),
            octave_errors=round(100.0 * e['oct'] / max(e['n'], 1), 2),
            median_cents=round(float(np.median(e['cents'])) if e['cents'] else -1, 2),
            delay_ms_median=round(float(np.median(dl)), 1) if len(dl) else None,
            delay_ms_p90=round(float(np.percentile(dl, 90)), 1) if len(dl) else None,
            two_periods_plus_frame_ms_median=round(float(np.median(2000.0 / hz + 4.0)), 1) if len(hz) else None,
            never_found=e['miss'])
        out['_per_note/%s/%s' % (fam, mode)] = e['per_note']
    out['cost'] = dict(seconds_of_audio=round(cost['seconds'], 1),
                       **{m + '_python_x_realtime': round(cost['seconds'] / max(v, 1e-9), 1) for m, v in cost.items() if m != 'seconds'})
    return out


if __name__ == '__main__':
    o = evaluate(sys.argv[1])
    o = {k: v for k, v in o.items() if not k.startswith('_')}
    print(json.dumps(o, indent=1))
    if len(sys.argv) > 2:
        json.dump(o, open(sys.argv[2], 'w'), indent=1)
