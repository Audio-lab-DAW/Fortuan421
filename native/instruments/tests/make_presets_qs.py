# task QS2 T6: writes presets_qs.h (QS1's 16 presets of docs/quasar-presets.json, as quasar_check plays them) from the json.
# Run from the repository root after QS1 changes the presets: python3 native/instruments/tests/make_presets_qs.py
import json, os
HERE = os.path.dirname(os.path.abspath(__file__))
d = json.load(open(os.path.join(HERE, '..', '..', '..', 'docs', 'quasar-presets.json')))
out = ['// made by make_presets_qs.py from docs/quasar-presets.json (task QS1 run 4); do not edit by hand', 'struct QsPreset { const char* name; const char* json; const char* notes; double secs, peak15, ends; };',
       'static const QsPreset kQsPresets[] = {']
for p in d['presets']:
    P = dict(d['defaults']); P.update(p['p']); P['b'] = dict(p.get('b') or {})
    notes = ','.join('%g:%g:%d' % (n[0], n[1], n[2]) for n in p['test']['notes'])
    m = p['measured']
    out.append('    {%s, %s, "%s", %g, %g, %g},' % (json.dumps(p['name']), json.dumps(json.dumps(P, separators=(',', ':'))), notes, p['test']['seconds'], m.get('peak_db_with_dsp_15', m['peak_db']), m['ends_s']))
out.append('};')
open(os.path.join(HERE, 'presets_qs.h'), 'w').write('\n'.join(out) + '\n')
print(len(d['presets']), 'presets')
