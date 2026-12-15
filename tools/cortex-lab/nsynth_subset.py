# for: task CX-L1 (15 Dec 2026)
# Test material for the tracker: voice, guitar and bass notes from NSynth (CC BY 4.0, Engel et al. 2017), the small test
# copy on Hugging Face (mteb/nsynth-mini, test split). Used only to measure; nothing from it is trained on or shipped.
#   python3 nsynth_subset.py /path/to/test-00000-of-00001.parquet OUT_DIR [per_family]
import io, json, os, sys, wave
import numpy as np
import pyarrow.parquet as pq

src, out = sys.argv[1], sys.argv[2]
per = int(sys.argv[3]) if len(sys.argv) > 3 else 60
os.makedirs(out, exist_ok=True)
t = pq.read_table(src, columns=['instrument_family_str', 'instrument_source_str', 'pitch', 'velocity', 'note_str', 'audio'])
want = {'voice': ('vocal',), 'guitar': ('guitar',), 'bass': ('bass',)}
rows = t.to_pylist()
rng = np.random.default_rng(7)
meta = []
for fam, keys in want.items():
    pick = [r for r in rows if r['instrument_family_str'] in keys and 31 <= r['pitch'] <= 91]
    # acoustic first (real players), then electronic, then synthetic
    order = {'acoustic': 0, 'electronic': 1, 'synthetic': 2}
    rng.shuffle(pick)
    pick.sort(key=lambda r: order.get(r['instrument_source_str'], 3))
    for r in pick[:per]:
        w = wave.open(io.BytesIO(r['audio']['bytes']))
        x = np.frombuffer(w.readframes(w.getnframes()), '<i2')
        name = '%s_%s.wav' % (fam, r['note_str'])
        with wave.open(os.path.join(out, name), 'wb') as o:
            o.setnchannels(1); o.setsampwidth(2); o.setframerate(w.getframerate()); o.writeframes(x.tobytes())
        meta.append(dict(file=name, family=fam, source=r['instrument_source_str'], midi=r['pitch'], velocity=r['velocity']))
json.dump(meta, open(os.path.join(out, 'notes.json'), 'w'), indent=0)
from collections import Counter
print(Counter((m['family'], m['source']) for m in meta))
