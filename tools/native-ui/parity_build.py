#!/usr/bin/env python3
"""Task NUI stage 0: builds docs/native-ui/parity.md and parity.json from the scan (parity_scan.py) and the hand-written
   behaviour list (docs/native-ui/behaviours.tsv, from the project's memory notes).

   python3 tools/native-ui/parity_scan.py --runtime --out /tmp/scan.json
   python3 tools/native-ui/parity_build.py /tmp/scan.json

Every line gets a stable id (kind:key), a stage (the plan's stage that ports it) and a checkbox. Re-running keeps the ticks:
a line ticked in the old parity.json stays ticked. A line can be moved to another stage by hand in stage_overrides.tsv."""
# for: task NUI0
import sys, os, re, json
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
D = os.path.join(ROOT, 'docs/native-ui')
SCAN = json.load(open(sys.argv[1] if len(sys.argv) > 1 else os.path.join(D, 'scan.json'), encoding='utf-8'))
RT = SCAN.get('runtime') or {}

STAGES = {
    1: '421Thalamus as a library', 2: 'Song document and undo', 3: 'App skeleton, platform layer, Skia', 4: 'UI core toolkit',
    5: 'Shared materials (light, glass, textures, dials, meters)', 6: 'Transport + arrangement that plays', 7: 'Arrangement editing',
    8: 'Mixer', 9: 'Devices and browser drawer', 10: 'Piano roll and MIDI editing', 11: 'Clips/Live view and loop dock',
    12: 'Controllers', 13: 'Plug-ins', 14: 'App frame (Settings, start screen, menus, updates...)', 15: 'Analysis and AI',
    16: 'Files, export, switch-over'}

# ordered: the first rule that matches wins. Matched against "id title task labels" in lower case.
RULES = [
    (13, r'\b(vst\w*|plug-?ins?|plug\w*|ara|vrc\w*|vsp\w*|vsb\w*|remote controls?)\b'),
    (12, r'\b(push\w*|p1\w*|ctl\w*|controllers?|mackie|mcu|hui|launchpad|apc|midi learn|osc|encoder\w*|pads?)\b'),
    (15, r'\b(stems?|stem\w+|sg\w*|cortex|cx\w*|synapse|snps|sing\w*|assistant|axolotl chat|ai\w*|voices?|vai\w*|vx\w*|generate|ftg\w*|a2m|a2d|audio to midi|sbx\w*|listening|ni\w*|insight\w*|frequency map|level journey|mono loss|high-pass hints|gain staging|kick and bass|clipping|clg\w*|why is this clipping|lufs\w*|reference|ftr\w*|analy\w+|spectrum|visuali[sz]er|viz\w*|ax[a-z]\w*|apx\w*|arf\w*|acm\w*|ais\w*|amx\w*)\b'),
    (10, r'\b(piano\w*|roll|pr[0-9]?\w*|quantize\w*|qz\w*|capture|cap\w*|chords?|chord\w*|scales?|keyboard piano|notes?|velocity|glide|pressure|ftsq|step sequencer|arp\w*|pic\w*|prm\w*|kbs\w*|cmb\w*)\b'),
    (11, r'\b(clip view|clips grid|clv\w*|launcher|session|ses|live view|live bars|lvb\w*|loop dock|dock\w*|shelf|latency|lvm\w*|scene\w*)\b'),
    (8, r'\b(mixer|mix\w*|mx\w*|faders?|sends?|strips?|master|cables?|cab\w*|vca|snapshots?|ftsn\w*|ft27\w*|mfg|add effect|level meters|gmc\w*|abx\w*)\b'),
    (9, r'\b(devices?|dev\w*|instruments?|browser|presets?|pres\w*|pbr\w*|dsm\w*|ib\w*|sbd|samples?|fx\w*|effects?|wavetable|wtu\w*|venom|vn\w*|proxima|acen|orbit|orb\w*|fractal|crk|element 115|lattice|latt|monolith|mlth|topograph|topo|keystone|kstone|modulators?|lfo\w*|dial\w*|kn|hcz\w*|track controls|envelopes?\b(?! layer)|env\w*|drums?|kit|physical|phy\w*)\b'),
    (7, r'\b(clips?|automation|aut\w*|asm\w*|tla\w*|tl\w*|envelope layers?|warp\w*|wz\w*|wfx\w*|wg\w*|pitch\w*|pe|fades?|split\w*|glue|scissors|repeats?|crp\w*|cet\w*|chl\w*|lanes?|track groups?|groups?|archive\w*|arv\w*|marquee|aed\w*|cdm\w*|cdv\w*|strip silence|bounce in place|consolidate|crop|tracks?|trk\w*|delete|undo|redo|copy|paste|cut|duplicate|select\w*|nudge\w*)\b'),
    (16, r'\b(export\w*|bounce\w*|bnc\w*|record\w*|rec|recording|render\w*|migration|mg\w*|import\w*|files?|open|save\w*|backups?|autosave|sar\w*|computer audio)\b'),
    (14, r'\b(settings?|set|st\d*\w*|sfb\w*|about|aba\w*|splash|start screen|ws\w*|updates?|upd\w*|notif\w*|toast|time machine|tm\w*|palette|shortcuts?|keys|tour|tut\w*|lessons?|lm\w*|help|crash\w*|themes?|theme\w*|perf\w*|ltp\w*|benchmark|bm\w*|tooltips?|tips?|workshop|xt\w*|templates?|new project|np|restore|rsv\w*|full screen|window\w*|wce\w*)\b'),
    (5, r'\b(light\w*|lsp\w*|glass\w*|textures?|txr\w*|frost\w*|grain|shadows?|bevel|lamp\w*|stereoscopes?|sse\w*)\b'),
    (6, r'\b(transport|ruler|playhead|ph\w*|map\w*|overview|ovw\w*|zoom\w*|scroll\w*|follow\w*|sections?|sec\w*|headers?|hdr\w*|waveforms?|waves?|tempo|snap\w*|gsn\w*|metronome|click|loop|play|stop|meters?|uv\w*|ds\w*)\b'),
    (4, r'\b(menus?|ctxm|ov\w*|dialogs?|dlg\w*|sheets?|tooltip|fwin|drag and drop)\b'),
    (1, r'\b(engine|thalamus|421thalamus|nb\w*|native engine|cpp\w*|ajob|ve\w*)\b'),
    (3, r'\b(gpu|graphics|renderer|retina|dpr|dock icon|icon)\b'),
]
RULES = [(s, re.compile(p)) for s, p in RULES]


def stage_of(*texts, default=14):
    t = ' '.join(x for x in texts if x).lower()
    for s, p in RULES:
        if p.search(t):
            return s
    return default


def ov_load():
    o = {}
    f = os.path.join(D, 'stage_overrides.tsv')
    if os.path.exists(f):
        for ln in open(f, encoding='utf-8'):
            if ln.strip() and not ln.startswith('#'):
                k, v = ln.rstrip('\n').split('\t')[:2]
                o[k] = int(v)
    return o


OV = ov_load()
OLD = {}
if os.path.exists(os.path.join(D, 'parity.json')):
    try:
        OLD = {x['id']: x for x in json.load(open(os.path.join(D, 'parity.json'), encoding='utf-8'))['items']}
    except Exception:
        OLD = {}
ITEMS = []


def item(kind, key, text, stage, area='', ref='', note=''):
    i = kind + ':' + key
    st = OV.get(i, stage)
    ITEMS.append({'id': i, 'kind': kind, 'stage': st, 'area': area, 'text': text, 'ref': ref, 'note': note,
                  'done': bool(OLD.get(i, {}).get('done'))})


def clean(t, n=150):
    t = re.sub(r'\s+', ' ', t or '').strip()
    return t if len(t) <= n else t[:n - 1].rstrip() + '…'


# ---- 1. behaviours from the memory notes (hand-written) ----
for ln in open(os.path.join(D, 'behaviours.tsv'), encoding='utf-8'):
    if not ln.strip() or ln.startswith('#'):
        continue
    st, area, text, src = (ln.rstrip('\n').split('\t') + ['', '', '', ''])[:4]
    key = re.sub(r'[^a-z0-9]+', '-', (src + '-' + text[:40]).lower()).strip('-')
    item('behaviour', key, text, int(st), area, src)

# ---- 2. commands and shortcuts ----
GROUP_STAGE = {'transport': 6, 'project': 16, 'edit': 7, 'arr': 7, 'view': 14, 'fx': 9, 'help': 14}
seen = set()
cmds = RT.get('commands') or [{'id': c['id'], 'name': c['name'], 'group': c['id'].split('.')[0], 'key': c['key']} for c in SCAN['doc_commands']]
for c in cmds + [dict(x, group=x['id'].split('.')[0], key='') for x in RT.get('cmdExtra', [])]:
    if c['id'] in seen:
        continue
    seen.add(c['id'])
    st = stage_of(c['id'], c['name'], default=GROUP_STAGE.get(c['group'], 14))
    if c['group'] == 'transport':
        st = 6 if 'capture' not in c['id'].lower() else 10
    item('command', c['id'], c['name'] + (f" (key {c['key']})" if c.get('key') else ''), st, 'Commands: ' + c['group'], 'commands registry (xtCommands)')

# ---- 3. windows and pop-ups ----
KNOWN = {'set': 'Settings', 'ib': 'Instrument / effects browser', 'dlg': 'Message dialog', 'np': 'New project', 'tmw': 'Time Machine',
         'updDlg': 'Updates', 'updCard': 'Update available card', 'ctxm': 'Context menu (menu engine)', 'tip': 'Tooltip', 'toast': 'Toast',
         'splash': 'About / splash', 'capPop': 'Capture window', 'mxsPop': 'Mixer settings pop-up', 'sbd': 'Samples drawer',
         'mapw': 'Map (overview strip)', 'cpuPop': 'CPU / performance box', 'lufsPop': 'Loudness pop-up', 'fxpop': 'Effect pop-up',
         'dsmenu': 'Preset wheel', 'a2d': 'Audio to drums', 'a2m': 'Audio to MIDI', 'mgM': 'Migration (install native app)',
         'wsS': 'Start screen', 'ovKeys': 'Keyboard shortcuts', 'ovPal': 'Command palette', 'lmg': 'Lessons', 'cabPop': 'Cables pop-up',
         'vxWin': 'Live voice changer', 'vaiWin': 'AI voices', 'fdPop': 'Fade pop-up', 'lvmPop': 'Latency settings', 'tmStyle': 'Theme style',
         'kbov': 'Keyboard piano overlay', 'nbVst': 'VST3 plug-ins', 'presWin': 'Presets window', 'sgCard': 'Stem split card',
         'trPal': 'Track colour palette', 'scOrb': 'Science orb', 'uywM': 'Update: what is new', 'mset': 'Mixer settings', 'fpsHud': 'Frame-rate read-out'}
SKIP_WIN = re.compile(r'(Ghost|Hand|Tick|Line|Bar|Zone|Drop|Chip|Spot|Lead|Bell|Css|Style)$|^(tut[a-z]|ibAdd|ibCancel|ibFoot|ibList|ibT|ibX|ibTry|setDone|msDone|mpReset|mpWhere|patE|patN|cdB|cdI|cdP|cdT|dlgC|dlgF|dlgI|dlgT)')
for w in SCAN['windows']:
    if SKIP_WIN.search(w['id']) and w['id'] not in KNOWN:
        continue
    t = KNOWN.get(w['id']) or w.get('title') or ''
    text = (t + f" (#{w['id']})") if t else f"#{w['id']}"
    item('window', w['id'], text + ' opens, looks and works the same', stage_of(w['id'], t, w['task']), 'Windows and pop-ups', 'task ' + w['task'] if w['task'] else '')

# ---- 4. menus ----
for m in SCAN['menus']:
    if not m['labels']:
        continue
    labs = [clean(x, 40) for x in m['labels'] if x.strip() and '${' not in x][:14]
    if not labs:
        continue
    item('menu', m['fn'], f"Menu from {m['fn']}(): " + ' · '.join(labs), stage_of(m['fn'], m['task'], ' '.join(labs)), 'Menus', 'task ' + m['task'] if m['task'] else '')

# ---- 5. Settings ----
TAB_STAGE = {'General': 14, 'Look': 5, 'Performance': 14, 'Shortcuts': 4, 'Arrange': 6, 'Mixer': 8, 'Audio': 14, 'Record and MIDI': 12, 'Project': 16, 'Export': 16}
SUB_STAGE = {'Recording': 16, 'Chord Match presets': 10, 'Editing': 7, 'Developer': 14}
sseen = set()
for pg in RT.get('settings', []):
    tab, sub = pg['tab'], re.sub(r'\d+$', '', pg['sub'])
    if tab == 'Shortcuts':
        continue  # the commands above carry the keys
    for r in pg['rows']:
        lab = clean(r['label'], 110)
        if not lab or len(lab) < 3 or (tab, lab) in sseen:
            continue
        sseen.add((tab, lab))
        opts = [clean(o, 24) for o in r.get('opts', []) if o.strip()][:8]
        text = f"Settings › {tab}{' › ' + sub if sub else ''}: {lab}" + (f" [{' / '.join(opts)}]" if opts and r['kind'] in ('choice', 'button') else '') + f" ({r['kind']})"
        item('setting', tab + '/' + lab[:60], text, SUB_STAGE.get(sub, TAB_STAGE.get(tab, 14)), 'Settings', 'Settings window (#set)')

# ---- 6. devices, instruments, preset tables ----
for d in RT.get('devices', []):
    item('device', d['type'], f"Device {d['name']} ('{d['type']}', {d.get('group') or 'no group'}): panel, picture, {len(d['params'])} parameters, presets", 9, 'Devices', 'FXDEF')
known_dev = {d['type'] for d in RT.get('devices', [])}
for d in SCAN['device_ids']:
    if d['type'] not in known_dev:
        item('device', d['type'], f"Device '{d['type']}' (control ids: {', '.join(d['controls'][:10])}{'…' if len(d['controls']) > 10 else ''})", 9, 'Devices', 'docs/ids-devices.txt')
for i in RT.get('instruments', []):
    item('instrument', i['key'], f"Instrument {i['name']} ('{i['key']}', {i.get('group') or 'no group'}): sound, panel, presets", 9, 'Instruments', 'PRESETS')
for n, c in (RT.get('presetTables') or {}).items():
    item('presets', n, f"Preset table {n}: {c} entries load and sound the same", 9, 'Preset banks', 'index.html')

# ---- 7. controllers ----
for c in SCAN['controllers']:
    item('controller', c['id'], f"Controller profile {c['name']} ('{c['id']}') works the same", 12, 'Controllers', 'ctlProf')

# ---- 8. feature list (About / help) ----
for f in SCAN['features']:
    item('feature', re.sub(r'[^a-z0-9]+', '-', f['name'].lower()), f"{f['name']}: {f['desc']}", stage_of(f['name'], f['desc'], default=14), 'Feature list (About)', 'AHF')

# ---- 9. desktop shell and engine ----
for m in SCAN['desktop']['modules']:
    item('shell', m['file'], f"{m['file']} ({m['lines']} lines): {clean(m['about'], 120) or 'shell module'}", stage_of(m['file'], m['about'], default=14), 'Desktop shell', 'desktop/')
for lab in SCAN['desktop']['menu_bar']:
    item('menubar', lab, f"Mac menu bar item: {lab}", 3 if lab in ('File', 'Edit', 'View', 'Window', 'Help', 'Zoom', 'Fortuan') else stage_of(lab, default=14), 'Native menu bar', 'desktop/main.js')
ipc_groups = {}
for ch in SCAN['desktop']['ipc']:
    k = re.sub(r'^al:', '', ch).split('-')[0]
    ipc_groups.setdefault(k, []).append(ch)
for k, chs in sorted(ipc_groups.items()):
    item('ipc', k, f"Shell service '{k}': {', '.join(chs)}", stage_of(k, ' '.join(chs), default=14), 'Shell services (ipc)', 'desktop/*.js')
for c in SCAN['engine']['commands']:
    item('engine', c['cmd'], f"421Thalamus command '{c['cmd']}' ({c['file']}) reachable through the libthalamus API", 1, 'Engine', c['file'])

# ---- 10. switches ----
SETK = {}
for x in RT.get('settings_switch_keys', []):
    for k in x['keys']:
        SETK.setdefault(k, x['tab'] + ' › ' + clean(x['label'], 60))
OLDW = re.compile(r'\b(old|back|previous|earlier|before|as before|revert\w*|restores?)\b', re.I)
FALLW = re.compile(r'\b(fallback|older engine|web engine|421Thalamus off|old engine|older shell|shell)\b', re.I)
SW = []
for s in SCAN['switches']:
    if not s['checks']:
        continue
    why = s['why']
    if s['name'] in SETK:
        status, plan = 'setting', 'keep as a Setting (' + SETK[s['name']] + ')'
    elif s['kind'] == 'flipped-in-app':
        status, plan = 'toggle', 'keep if Ilja uses it (a toggle in the app flips it); else drop'
    elif FALLW.search(why):
        status, plan = 'fallback', 'drop: native has one path'
    elif OLDW.search(why):
        status, plan = 'decided', 'drop: build only the new behaviour'
    else:
        status, plan = 'kill', 'drop: the feature is ported as on'
    SW.append({'name': s['name'], 'task': s['task'], 'fn': s['fn'], 'checks': s['checks'], 'why': why, 'status': status, 'plan': plan,
               'drop': plan.startswith('drop')})

# ---- write ----
for x in ITEMS:
    x['stage'] = int(x['stage'])
ITEMS.sort(key=lambda x: (x['stage'], x['area'], x['kind'], x['text'].lower()))
json.dump({'version': SCAN.get('version') or RT.get('version'), 'generated_by': 'tools/native-ui/parity_build.py', 'stages': STAGES,
           'items': ITEMS, 'switches': SW}, open(os.path.join(D, 'parity.json'), 'w', encoding='utf-8'), indent=1, ensure_ascii=False)

cnt = {}
for x in ITEMS:
    cnt[x['stage']] = cnt.get(x['stage'], 0) + 1
L = []
L.append('# Fortuan native app: parity list')
L.append('')
L.append(f"Everything the Electron app does (page v{SCAN.get('version') or RT.get('version')}), grouped by the stage of the native plan that ports it.")
L.append('The Electron app stays the daily app until every line here is ticked. Generated by `tools/native-ui/parity_build.py` from')
L.append('`parity_scan.py` (index.html, desktop/, native/, a headless run of the page) and `behaviours.tsv` (the project memory notes).')
L.append('Tick a line by setting `"done": true` in parity.json (or `[x]` here and in parity.json together); a rebuild keeps ticks.')
L.append('Move a line to another stage with a row in `stage_overrides.tsv` (`<id>\\t<stage>`). Every stage thread reads its own section first.')
L.append('')
L.append('| Stage | What | Lines | Done |')
L.append('|---|---|---|---|')
for s in sorted(STAGES):
    n = cnt.get(s, 0)
    d = sum(1 for x in ITEMS if x['stage'] == s and x['done'])
    L.append(f"| {s} | {STAGES[s]} | {n} | {d} |")
L.append(f"| | Switch audit (below) | {len(SW)} switches, {sum(1 for x in SW if x['drop'])} to drop | |")
L.append('')
for s in sorted(STAGES):
    L.append(f"## Stage {s}: {STAGES[s]}")
    L.append('')
    area = None
    for x in [x for x in ITEMS if x['stage'] == s]:
        if x['area'] != area:
            area = x['area']
            L.append(f"### {area}")
            L.append('')
        ref = f" _({x['ref']})_" if x['ref'] else ''
        L.append(f"- [{'x' if x['done'] else ' '}] {x['text']}{ref} `{x['id']}`")
    L.append('')
L.append('## Switch audit: the UI.x=false off switches')
L.append('')
L.append(f"{len(SW)} switches are checked against false in index.html (`UI.x===false` / `UI.x!==false`). Status:")
for st, txt in [('setting', 'flipped by a Settings switch: keep as a Setting'), ('toggle', 'flipped by a button or menu in the app: keep only if Ilja uses it'),
                ('decided', 'brings an older look or behaviour back: the choice is made, drop'), ('fallback', 'falls back to the web engine / an older shell: drop, native has one path'),
                ('kill', 'safety off switch for a feature: drop, the feature is ported as on')]:
    L.append(f"- **{st}** ({sum(1 for x in SW if x['status'] == st)}): {txt}")
L.append('')
L.append('| Switch | Task | Status | Native plan | What it does (comment next to it, or the function that checks it) |')
L.append('|---|---|---|---|---|')
for x in sorted(SW, key=lambda x: (['setting', 'toggle', 'decided', 'fallback', 'kill'].index(x['status']), x['name'].lower())):
    w = clean(x['why'], 170).replace('|', '/') or f"(no comment; checked in {x['fn']}(), {x['checks']}×)"
    L.append(f"| `{x['name']}` | {x['task']} | {x['status']} | {x['plan']} | {w} |")
L.append('')
open(os.path.join(D, 'parity.md'), 'w', encoding='utf-8').write('\n'.join(L))
print('items', len(ITEMS), {s: cnt.get(s, 0) for s in sorted(STAGES)}, 'switches', len(SW))
