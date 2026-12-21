#!/usr/bin/env python3
"""Makes native/app/mixer/fx_table.inc (task NUI stage 8): the Mixer's add-effect grid and short names, from the page.
Usage: python3 tools/native-app/mixer_fx_table.py   (run from the repo root after FXDEF, FXCAT or SDL_FX change)
Sources: native/model/params.json (FXDEF names and defaults, made by tools/native-lab/model_params_dump.js) and
index.html's FXCAT (categories) and SDL_FX / SDL_INST (the mixer's short names)."""
import json, re, sys, pathlib

root = pathlib.Path(__file__).resolve().parents[2]
html = (root / 'index.html').read_text(encoding='utf-8')
params = json.loads((root / 'native/model/params.json').read_text())['fx']

def js_obj(name):
    m = re.search(r'const ' + name + r'=\{(.*?)\};', html, re.S)
    if not m: sys.exit('missing ' + name)
    return dict(re.findall(r"(\w+):'([^']*)'", m.group(1)))

cat = re.search(r"const FXCAT=(\[\[.*?\]\]\]),", html).group(1)
cats = json.loads(cat.replace("'", '"'))
short = js_obj('SDL_FX'); short.update({'glue': 'Glue', 'dbus': 'DrumBus'})
inst = js_obj('SDL_INST')
def full_name(t):
    for pat in (r"'" + t + r"',\{name:'([^']+)'", r"[\s,{]" + t + r":\{name:'([^']+)'", r"\b" + t + r"=\{name:'([^']+)'"):
        m = re.search(pat, html)
        if m: return m.group(1)
    return params.get(t, {}).get('name') or short.get(t) or t
def group_of(t):
    m = re.search(r"'" + t + r"',\{name:'[^']+'.{0,40}?grp:\['([^']+)'", html)
    return m.group(1) if m else 'More'
for c in cats:  # the page adds these two at start-up (task GDB)
    if c[0] == 'Dynamics' and 'glue' not in c[1]: c[1].insert(c[1].index('comp') + 1, 'glue')
    if c[0] == 'Colour & distortion' and 'dbus' not in c[1]: c[1].append('dbus')

# every effect with a mixer short name is offered; the ones FXCAT does not list go in their device group (grp) or More
listed = {t for _, ts in cats for t in ts}
skip = {'vst3', 'ftrack', 'crk', 'rmat', 'fila', 'voice', 'measure', 'bnotes', 'filter2', 'chord', 'arp', 'mutil'}  # need their own panel or a MIDI track
extra = {}
for t in short:
    if t in listed or t in skip: continue
    extra.setdefault(group_of(t), []).append(t)
for g, ts in extra.items():
    for c in cats:
        if c[0] == g: c[1].extend(ts); break
    else: cats.append([g, ts])
types = sorted({t for _, ts in cats for t in ts})

def q(s): return json.dumps(s, ensure_ascii=False)
out = ['// made by tools/native-app/mixer_fx_table.py from index.html (FXCAT, SDL_FX, SDL_INST) and native/model/params.json; do not edit',
       'static const FxCat kFxCats[] = {']
for name, ctypes in cats:
    out.append('  {%s, {%s}},' % (q(name), ', '.join(q(t) for t in ctypes)))
out.append('};')
out.append('static const FxDef kFxDefs[] = {')
for t in types:
    d = params.get(t, {'p': {}})
    ps = ', '.join('{%s, %r}' % (q(k), float(v[2])) for k, v in d['p'].items())
    out.append('  {%s, %s, %s, {%s}},' % (q(t), q(full_name(t)), q(short.get(t, t[:7])), ps))
out.append('};')
out.append('static const std::pair<const char*, const char*> kInstShort[] = {')
out.append('  ' + ', '.join('{%s, %s}' % (q(k), q(v)) for k, v in inst.items()))
out.append('};')
(root / 'native/app/mixer/fx_table.inc').write_text('\n'.join(out) + '\n', encoding='utf-8')
print('fx_table.inc:', len(types), 'effects,', len(cats), 'categories')
