#!/usr/bin/env python3
"""Task PX (performance lead): the frame budget harness every performance lane uses (PA, PM, PW, PX).

Opens the app with the Fractals song (the release gate's song), sets a window size and zoom, opens the mixer and the
devices panel, plays for some seconds and prints where each frame's milliseconds go: the app's own performance recorder's
areas (arrangement, playhead and clock, meters and scopes, glass, devices panel, mixer, overview, piano roll, other and
'other' by name), style/layout/paint, Chromium's own counters (script, style, layout per frame), element and canvas
counts and the web engine's load. Then the same for the idle app. Writes JSON and can check a budget.

  python3 tools/perf/frame_budget.py                         both sizes, 10 s each, table + tools/perf/out/frame_budget.json
  python3 tools/perf/frame_budget.py --size 4k --secs 6      one size (4k = 3840x2160 zoom 1.5, the user's; gate = 2194x1139 at 1.75x)
  python3 tools/perf/frame_budget.py --check                 also compare with tools/perf/budget.json and baseline.json: prints
                                                             'PERF WARN' lines, exit code stays 0 (add --strict to fail)
  python3 tools/perf/frame_budget.py --save-baseline         PX only: write the numbers as the new tools/perf/baseline.json
  python3 tools/perf/frame_budget.py --ab old.html new.html  before/after of one change: both files, interleaved, a short table
  python3 tools/perf/frame_budget.py --gpu                   real GPU (a Mac or a machine with one; headed where needed)
  python3 tools/perf/frame_budget.py --uncapped              no vsync and no frame limit: how many frames the page could reach
  The real desktop app (Electron, with 421Brain when an engine is given): node tools/perf/frame_budget_electron.js (same output).

What the numbers mean. Headless Chromium in the cloud has no GPU (SwiftShader) and a slow shared CPU, so frames per second
and 'unseen' time are NOT the Mac's. The page's own work (scripts, style, layout: ms a frame per area, and ms per second of
wall time) is CPU work and compares well between runs on one machine: use it for before/after. 'bench' is a fixed piece
of work; a regression check divides by it so a slower runner does not warn. The truth for the 240 fps goal is the report
recorded on the user's Mac (Settings > Performance > Record), docs/perf/report-*.txt."""
import sys, os, json, time, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
SIZES = {'4k': dict(w=3840, h=2160, dsf=1, zoom=1.5, label="3840x2160, zoom 1.5 (the user's screen)"),
         'small': dict(w=1600, h=900, dsf=1, zoom=1.0, label='1600x900 (quick look; not part of both)'),
         'gate': dict(w=2194, h=1139, dsf=1.75, zoom=1.0, label='2194x1139 at 1.75x (the release gate)')}
AREAS = ['arrangement', 'playhead and clock', 'meters and scopes', 'glass', 'devices panel', 'mixer', 'overview', 'piano roll', 'other']

def measure(pw, idx, size, a):
    from alsong import alsong
    s = SIZES[size]; src = open(idx, encoding='utf-8').read()
    args = ['--autoplay-policy=no-user-gesture-required']
    args += ['--enable-gpu', '--ignore-gpu-blocklist', '--enable-gpu-rasterization'] if a.gpu else ['--use-angle=swiftshader', '--enable-unsafe-swiftshader']
    if a.uncapped: args += ['--disable-frame-rate-limit', '--disable-gpu-vsync']
    b = pw.chromium.launch(args=args, headless=not a.headed, **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
    try:
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
        pg = cx.new_page(); errs = []; pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, 'px_measure.js'), encoding='utf-8').read())   # eval in the app's own scope
        st = pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=not a.auto_mode, mixer=not a.no_mixer, devices=not a.no_devices, settings=a.settings, bars=a.bars, beat=a.beat, glass=a.glass))
        st['bench'] = pg.evaluate('__PX.bench()'); st['size'] = size; st['label'] = s['label']
        cdp = None
        try: cdp = cx.new_cdp_session(pg); cdp.send('Performance.enable')
        except Exception: cdp = None
        def metrics():
            if not cdp: return {}
            try: return {m['name']: m['value'] for m in cdp.send('Performance.getMetrics')['metrics']}
            except Exception: return {}
        def phase(secs):
            m0 = metrics(); t0 = pg.evaluate('__PX.now()'); pg.wait_for_timeout(int(secs * 1000)); t1 = pg.evaluate('__PX.now()'); m1 = metrics()
            o = pg.evaluate('([a,b])=>__PX.collect(a,b)', [t0, t1]); n = max(1, o.get('frames', 1))
            if m0 and m1:   # Chromium's own main-thread counters, per frame (they include work outside animation frames)
                d = lambda k: (m1.get(k, 0) - m0.get(k, 0))
                o['chromium'] = dict(script=round(d('ScriptDuration') * 1000 / n, 3), style=round(d('RecalcStyleDuration') * 1000 / n, 3), layout=round(d('LayoutDuration') * 1000 / n, 3),
                                     task=round(d('TaskDuration') * 1000 / n, 3), styleCount=round(d('RecalcStyleCount') / n, 2), layoutCount=round(d('LayoutCount') / n, 2),
                                     mainThreadBusy=round(d('TaskDuration') / max(.001, (t1 - t0) / 1000), 3))
            return o, t0, t1
        out = dict(setup=st, errors=errs)
        r = pg.evaluate('b=>__PX.play(b)', a.beat); pg.wait_for_timeout(2500)
        out['playing'], t0, t1 = phase(a.secs); out['playing']['started'] = r
        if a.report: out['report'] = pg.evaluate('([a,b])=>__PX.report(a,b)', [t0, t1])
        pg.evaluate('__PX.stop()'); pg.wait_for_timeout(4500)     # 'calm' starts 3 s after the last input
        out['idle'], _, _ = phase(max(3, a.secs / 2))
        out['errors'] = errs
        return out
    finally:
        b.close()

def table(name, o):
    st = o['setup']; L = []
    L.append('== %s: Fortuan 4:2:1 %s, %s, window %sx%s css px, pixel ratio %s, zoom %s, %.1f million pixels' % (name, st['version'], st['label'], st['win'][0], st['win'][1], st['dpr'], st['zoom'], st['drawnMP']))
    L.append('   song %d tracks, %d clips, %d notes · %.0f bars across, follow %s · mixer %s · devices %s (%d shown) · %s' % (st['tracks'], st['clips'], st['notes'], st['barsAcross'], st['follow'], 'open' if st['mixer'] else 'closed', 'open' if st['devices'] else 'closed', st['devicesShown'], st['settings']))
    L.append('   graphics: %s · bench %.1f ms · 421Thalamus %s' % (st['gpu'][:70], st['bench'], 'plays' if st['brain'] else 'off (web engine)'))
    for ph in ('playing', 'idle'):
        p = o.get(ph) or {}
        if p.get('error'): L.append('   %s: %s' % (ph, p['error'])); continue
        L.append('   %-8s %5.1f fps · interval median %.1f ms · PAGE WORK %.2f ms a frame (scripts %.2f + style/layout/paint %.2f + event drawing %.2f) = %.0f ms a second · unseen %.1f ms · long frames %d' % (
            ph.upper(), p['fps'], p['interval']['median'], p['pageWork'], p['scripts']['avg'], p['stylePaint']['avg'], p['eventDrawing'], p['pageWorkPerSec'], p['unseen'], p['longFrames']))
        L.append('      areas, ms a frame (ms a second): ' + ' · '.join('%s %.2f (%.0f)' % (k, p['areas'].get(k, 0), p.get('areasPerSec', {}).get(k, 0)) for k in sorted(AREAS, key=lambda k: -p['areas'].get(k, 0))))
        if p.get('other'): L.append('      other, by name: ' + ' · '.join('%s %.2f' % (k, v) for k, v in list(p['other'].items())[:9] if v >= .005))
        c = p.get('chromium')
        if c: L.append('      Chromium main thread (ms a frame): script %.2f · style %.2f (%.1f recalcs) · layout %.2f (%.1f layouts) · all tasks %.2f · busy %.0f %%' % (c['script'], c['style'], c['styleCount'], c['layout'], c['layoutCount'], c['task'], c['mainThreadBusy'] * 100))
        w = p.get('webEngine') or {}
        L.append('      page: %d elements · %d canvases (%d shown, %.1f of %.1f million canvas pixels shown) · web engine %s, load %s (peak %s), %s live worklet processors' % (
            p['elements'], p['canvases'], p['canvasesShown'], p['canvasShownMP'], p['canvasMP'], w.get('state'), pct(w.get('loadAvg')), pct(w.get('loadPeak')), w.get('processors')))
    if o.get('errors'): L.append('   PAGE ERRORS: ' + ' | '.join(o['errors'][:3]))
    return '\n'.join(L)

def pct(v): return '–' if v is None else '%d %%' % round(v * 100)

def check(res, strict=False):
    """The perf budget: warns, never blocks (exit 0) unless --strict. Absolute budgets are the Mac's targets (docs/perf/plan.md);
    the regression check compares with tools/perf/baseline.json, divided by 'bench' so a slower runner does not warn."""
    B = json.load(open(os.path.join(HERE, 'budget.json'))); warns = []
    base = {}
    try: base = json.load(open(os.path.join(HERE, 'baseline.json')))
    except Exception: pass
    for name, o in res['sizes'].items():
        for ph in ('playing', 'idle'):
            p = o.get(ph) or {}; bud = B.get(ph) or {}
            if p.get('error'): warns.append('%s %s: not measured (%s)' % (name, ph, p['error'])); continue
            if p['pageWork'] > bud.get('pageWork', 1e9): warns.append('%s %s: page work %.2f ms a frame is over the budget %.2f ms' % (name, ph, p['pageWork'], bud['pageWork']))
            for k, lim in (bud.get('areas') or {}).items():
                if p['areas'].get(k, 0) > lim: warns.append('%s %s: %s %.2f ms a frame is over its budget %.2f ms' % (name, ph, k, p['areas'][k], lim))
            if ph == 'playing' and p.get('webEngine', {}).get('processors') and o['setup'].get('brain'): warns.append('%s: %d web worklet processors live while 421Thalamus plays' % (name, p['webEngine']['processors']))
            bp = ((base.get('sizes') or {}).get(name) or {}).get(ph)
            if bp and not bp.get('error'):
                k = o['setup']['bench'] / max(.01, base['sizes'][name]['setup']['bench']); tol = B.get('regression', 1.15)
                if p['pageWorkPerSec'] > bp['pageWorkPerSec'] * k * tol + 3: warns.append('%s %s: page work %.0f ms a second, baseline %.0f (v%s, this machine is %.2fx its speed): slower by more than %d %%' % (name, ph, p['pageWorkPerSec'], bp['pageWorkPerSec'], base.get('version'), 1 / k, round((tol - 1) * 100)))
    print('\n== PERF BUDGET (warns only%s): %d warning%s' % ('' if not strict else ', strict', len(warns), '' if len(warns) == 1 else 's'))
    for w in warns: print('PERF WARN ' + w)
    gs = os.environ.get('GITHUB_STEP_SUMMARY')
    if gs:
        with open(gs, 'a') as f: f.write('### Perf budget (task PX): %d warnings\n\n' % len(warns) + ''.join('- %s\n' % w for w in warns) + '\n```\n' + res.get('text', '') + '\n```\n')
    return warns

def main():
    ap = argparse.ArgumentParser(description='Frame budget harness (task PX)')
    ap.add_argument('index', nargs='?', default=os.path.join(ROOT, 'index.html'))
    ap.add_argument('--size', choices=list(SIZES) + ['both'], default='both'); ap.add_argument('--secs', type=float, default=10); ap.add_argument('--beat', type=float, default=16)
    ap.add_argument('--json', default=os.path.join(HERE, 'out', 'frame_budget.json')); ap.add_argument('--report', action='store_true', help="keep the app's own text report in the JSON")
    ap.add_argument('--gpu', action='store_true'); ap.add_argument('--headed', action='store_true'); ap.add_argument('--uncapped', action='store_true')
    ap.add_argument('--auto-mode', action='store_true', help='leave performance mode as the app chose (default: off, the full look)')
    ap.add_argument('--bars', type=float, default=16, help='bars across the arrangement (the view then follows the playhead); 0 = as the song opens (whole song, only the playhead moves)')
    ap.add_argument('--glass', choices=['glass', 'light', 'solid'], help='pin the glass level (default: as the app starts). In the cloud the software blur starves the frame: solid shows the script areas more steadily')
    ap.add_argument('--no-mixer', action='store_true'); ap.add_argument('--no-devices', action='store_true')
    ap.add_argument('--settings', action='store_true', help='also open the Settings window (the user\'s 21:47 report: mixer + Settings + devices open while playing)')
    ap.add_argument('--check', action='store_true'); ap.add_argument('--strict', action='store_true'); ap.add_argument('--save-baseline', action='store_true')
    ap.add_argument('--check-json', metavar='FILE', help='check a JSON written earlier (also frame_budget_electron.js) against the budget, measure nothing')
    ap.add_argument('--ab', nargs=2, metavar=('OLD', 'NEW'), help='before/after: two index.html files, interleaved'); ap.add_argument('--rounds', type=int, default=2)
    a = ap.parse_args()
    if a.check_json:
        res = json.load(open(a.check_json)); w = check(res, a.strict); return 1 if (a.strict and w) else 0
    from playwright.sync_api import sync_playwright
    sizes = ['4k', 'gate'] if a.size == 'both' else [a.size]
    with sync_playwright() as pw:
        if a.ab:
            rows = {}
            for rnd in range(a.rounds):
                for tag, f in (('old', a.ab[0]), ('new', a.ab[1])):
                    for sz in sizes:
                        o = measure(pw, f, sz, a); rows.setdefault((sz, tag), []).append(o); print('.', end='', flush=True)
            print(); res = dict(ab=True, rows={})
            med = lambda v: sorted(v)[len(v) // 2] if len(v) % 2 else sum(sorted(v)[len(v) // 2 - 1:len(v) // 2 + 1]) / 2
            for sz in sizes:
                print('== before/after, %s (%d rounds, medians; ms a frame · ms a second)' % (SIZES[sz]['label'], a.rounds))
                for ph in ('playing', 'idle'):
                    g = lambda tag, f: med([f(o[ph]) for o in rows[(sz, tag)] if not o[ph].get('error')] or [0])
                    for label, f in [('page work', lambda p: p['pageWork']), ('page work a second', lambda p: p['pageWorkPerSec']), ('scripts', lambda p: p['scripts']['avg']), ('style/layout/paint', lambda p: p['stylePaint']['avg'])] + [(k, (lambda k: lambda p: p['areas'].get(k, 0))(k)) for k in AREAS]:
                        o_, n_ = g('old', f), g('new', f); res['rows']['%s %s %s' % (sz, ph, label)] = [o_, n_]
                        if o_ >= .02 or n_ >= .02: print('   %-8s %-20s %8.2f -> %8.2f  (%+.0f %%)' % (ph, label, o_, n_, (n_ - o_) / o_ * 100 if o_ else 0))
            os.makedirs(os.path.dirname(a.json), exist_ok=True); json.dump(res, open(a.json, 'w'), indent=1); return 0
        res = dict(tool='tools/perf/frame_budget.py', when=time.strftime('%Y-%m-%d %H:%M UTC', time.gmtime()), secs=a.secs, sizes={})
        txt = []
        for sz in sizes:
            o = measure(pw, a.index, sz, a); res['sizes'][sz] = o; res['version'] = o['setup']['version']; t = table(sz, o); txt.append(t); print(t, flush=True)
    res['text'] = '\n'.join(txt)
    os.makedirs(os.path.dirname(a.json), exist_ok=True); json.dump(res, open(a.json, 'w'), indent=1); print('JSON: ' + os.path.relpath(a.json, ROOT))
    if a.save_baseline:
        slim = dict(version=res['version'], when=res['when'], sizes={k: {x: v[x] for x in ('setup', 'playing', 'idle')} for k, v in res['sizes'].items()})
        for v in slim['sizes'].values(): v['setup'] = {x: v['setup'][x] for x in ('bench', 'win', 'dpr', 'zoom', 'tracks', 'notes', 'gpu', 'settings')}
        json.dump(slim, open(os.path.join(HERE, 'baseline.json'), 'w'), indent=1); print('baseline saved')
    if a.check:
        w = check(res, a.strict); return 1 if (a.strict and w) else 0
    return 0

if __name__ == '__main__': sys.exit(main())
