# for: task CX-L2 (15 Dec 2026)
# Measures the Live "Low notes" switch (plan section 8: off by default so Live stays fast; notes under ~150 Hz only track
# when it is on) on low material: NSynth bass (electronic and synthetic) and the low acoustic strings, brass and reeds
# (NSynth CC BY 4.0, measuring only). Writes refs/lownotes_report.json.
#   python3 lownotes_eval.py PATH/train.parquet
import io, json, os, sys, tempfile, wave
import numpy as np
from common import LAB, midi_to_hz
from features import track_live, LOW_OFF_HZ
import tracker_eval


def subset(parquet, out, per=70):
    import pyarrow.parquet as pq
    t = pq.read_table(parquet, columns=['instrument_family_str', 'instrument_source_str', 'pitch', 'velocity', 'note_str', 'audio'])
    rng = np.random.default_rng(11); meta = []
    for fam, srcs, lo, hi in (('bass', ('electronic', 'synthetic'), 28, 64), ('string', ('acoustic',), 28, 60),
                              ('brass', ('acoustic',), 28, 60), ('reed', ('acoustic',), 28, 60)):
        rows = [r for r in t.to_pylist() if r['instrument_family_str'] == fam and r['instrument_source_str'] in srcs and lo <= r['pitch'] <= hi]
        rng.shuffle(rows)
        for r in rows[:per]:
            w = wave.open(io.BytesIO(r['audio']['bytes'])); x = w.readframes(w.getnframes())
            name = '%s_%s.wav' % (fam, r['note_str'])
            with wave.open(os.path.join(out, name), 'wb') as o:
                o.setnchannels(1); o.setsampwidth(2); o.setframerate(w.getframerate()); o.writeframes(x)
            meta.append(dict(file=name, family='low-' + fam, source='acoustic', midi=r['pitch'], velocity=r['velocity']))
    json.dump(meta, open(os.path.join(out, 'notes.json'), 'w'))


def main():
    d = tempfile.mkdtemp()
    subset(sys.argv[1], d)
    o = tracker_eval.evaluate(d, (('on', lambda x: track_live(x, low_notes=True)), ('off', lambda x: track_live(x, low_notes=False))))
    rep = {}
    for k, v in o.items():
        if not k.startswith('_per_note/'):
            continue
        _, fam, mode = k.split('/')
        for band, sel in (('under_150', lambda h: h < LOW_OFF_HZ), ('150_up', lambda h: h >= LOW_OFF_HZ)):
            notes = [n for n in v if sel(n['hz'])]
            n = sum(x['n'] for x in notes)
            dl = [x['delay'] for x in notes if x['delay'] is not None]
            rep['%s/%s/%s' % (fam, band, mode)] = dict(
                notes=len(notes), accuracy=round(100.0 * sum(x['ok'] for x in notes) / max(n, 1), 1),
                octave_errors=round(100.0 * sum(x['oct'] for x in notes) / max(n, 1), 1),
                delay_ms_median=round(float(np.median(dl)), 1) if dl else None,
                delay_ms_p90=round(float(np.percentile(dl, 90)), 1) if dl else None, never_found=len(notes) - len(dl))
    rep['note'] = ('on = Live with Low notes on (periods down to 50 Hz), off = the default (periods down to %d Hz). Accuracy = '
                   'frames within 50 cents of SwiftF0 where SwiftF0 is sure; octave = off by one or two octaves; delay = onset '
                   'to 3 agreeing frames, the frame included.' % LOW_OFF_HZ)
    json.dump(rep, open(os.path.join(LAB, 'refs', 'lownotes_report.json'), 'w'), indent=1)
    print(json.dumps(rep, indent=1))


if __name__ == '__main__':
    main()
