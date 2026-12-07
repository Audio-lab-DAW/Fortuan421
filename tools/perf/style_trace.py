#!/usr/bin/env python3
"""Task PX (performance lead): who makes the page restyle and lay out? A Chromium trace of the app playing (or idle),
same setup as frame_budget.py (Fractals, 4k at zoom 1.5, mixer and devices open), read three ways:

  1. the main thread's biggest events, in ms a SECOND (style = UpdateLayoutTree, layout, paint, commit, script);
  2. every style recalculation and layout by the code that FORCED it (a box or style read, or a canvas font change, right
     after a write in the same frame), with its call stack and how many elements it restyled; 'frame' rows are the
     ordinary once-a-frame ones;
  3. with --why: what scheduled the restyles (changed class, attribute, :has(), inline style) and where from.

  python3 tools/perf/style_trace.py                       playing, glass solid, 5 s
  python3 tools/perf/style_trace.py --idle --why          the idle app, with the reasons
  python3 tools/perf/style_trace.py --index other.html --glass glass --size gate --secs 8 --keep trace.json

Read it right: a FORCED row with many elements is a write that dirties a large part of the page followed by a read; fix
the write (see tools/perf/px/px2a_edit.py: one body:has() rule restyled 1400 spans 14 times a second) or move the read
before the writes. Line numbers are index.html's. ms are the cloud's (slow CPU): compare before and after, not with the Mac."""
import sys, os, json, argparse, collections
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, HERE)
CATS = os.environ.get('PX_CATS','').split(',')*bool(os.environ.get('PX_CATS')) + ['devtools.timeline', 'disabled-by-default-devtools.timeline', 'disabled-by-default-devtools.timeline.stack']
SCRIPT = ('FunctionCall', 'EvaluateScript', 'v8.callFunction', 'TimerFire', 'FireAnimationFrame', 'EventDispatch')

def record(a):
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
        try:
            cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
            pg = cx.new_page(); pg.on('pageerror', lambda e: print('page error:', str(e)[:300]))
            pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
            pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
            pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, 'px_measure.js'), encoding='utf-8').read())
            pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=a.settings, bars=16, beat=0, glass=a.glass))
            pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
            if a.idle: pg.evaluate('__PX.stop()'); pg.wait_for_timeout(6000)
            if a.eval: print('eval:', pg.evaluate('c=>{try{return String(AudioLab.run(c))}catch(e){return "error "+e}}', a.eval)); pg.wait_for_timeout(1500)
            b.start_tracing(page=pg, categories=CATS + (['disabled-by-default-devtools.timeline.invalidationTracking'] if a.why else []))
            if a.mouse:
                import time as _t; t0 = _t.time(); i = 0; bx = pg.evaluate("(()=>{const b=document.getElementById('bHcz');if(!b)return [400,300];const r=b.getBoundingClientRect();return [r.left+r.width/2,r.top+r.height/2]})()")
                while _t.time() - t0 < a.secs:
                    i += 1; pg.mouse.move(bx[0] + 40 + (i % 40) * 4, bx[1] + 30 + (i % 7) * 3); pg.wait_for_timeout(16)
            else:
                pg.wait_for_timeout(int(a.secs * 1000))
            return b.stop_tracing()
        finally:
            b.close()

def stack_of(st, n=5):
    return ' < '.join('%s:%s' % (f.get('functionName') or '?', f.get('lineNumber')) for f in (st or [])[:n])

def report(ev, why, top=28):
    tc = collections.Counter((e.get('pid'), e.get('tid')) for e in ev if e.get('name') in ('UpdateLayoutTree', 'Layout', 'Paint'))
    if not tc: print('no style or layout events in the trace'); return {}
    main = tc.most_common(1)[0][0]
    E = sorted((e for e in ev if (e.get('pid'), e.get('tid')) == main and e.get('ph') == 'X'), key=lambda e: (e['ts'], -e.get('dur', 0)))
    span = max(.001, (E[-1]['ts'] - E[0]['ts']) / 1e6); tot = collections.Counter(); cnt = collections.Counter()
    for e in E: tot[e['name']] += e.get('dur', 0); cnt[e['name']] += 1
    print('1. main thread, %.1f s: ms a second (times a second)' % span)
    for n, d in tot.most_common(12): print('   %8.1f (%6.1f)  %s' % (d / 1000 / span, cnt[n] / span, n))
    st = []; F = collections.Counter(); FC = collections.Counter(); EL = collections.Counter()
    for e in E:
        while st and st[-1]['ts'] + st[-1].get('dur', 0) <= e['ts']: st.pop()
        if e['name'] in ('Layout', 'UpdateLayoutTree'):
            a = e.get('args', {}); forced = any(x['name'] in SCRIPT for x in st)
            k = ('FORCED ' if forced else 'frame  ') + ('style  ' if e['name'] == 'UpdateLayoutTree' else 'layout ') + (stack_of((a.get('beginData') or {}).get('stackTrace') or a.get('stackTrace')) if forced else '')
            F[k] += e.get('dur', 0); FC[k] += 1; EL[k] += a.get('elementCount') or 0
        st.append(e)
    print('2. style and layout by what forced it: ms a second, times a second, elements each, call stack (function:line)')
    for k, d in F.most_common(top): print('   %7.2f %6.1f %6.0f  %s' % (d / 1000 / span, FC[k] / span, EL[k] / max(1, FC[k]), k[:230]))
    forced = sum(d for k, d in F.items() if k.startswith('FORCED')) / 1000 / span
    out = dict(seconds=round(span, 2), styleMsPerSecond=round(tot['UpdateLayoutTree'] / 1000 / span, 1), layoutMsPerSecond=round(tot['Layout'] / 1000 / span, 1),
               forcedMsPerSecond=round(forced, 1), scriptMsPerSecond=round(tot['FunctionCall'] / 1000 / span, 1),
               top=[dict(what=k, ms=round(d / 1000 / span, 2), perSecond=round(FC[k] / span, 1), elements=round(EL[k] / max(1, FC[k]))) for k, d in F.most_common(top)])
    print('   style %.1f + layout %.1f ms a second, of which forced inside scripts %.1f' % (out['styleMsPerSecond'], out['layoutMsPerSecond'], forced))
    if why:
        C = collections.Counter()
        for e in ev:
            n = e.get('name', '')
            if n in ('ScheduleStyleInvalidationTracking', 'StyleRecalcInvalidationTracking'):
                d = dict(e.get('args', {}).get('data', {})); s = stack_of(d.get('stackTrace'), 4)
                C['%s | %s | %s' % (d.get('nodeName', '')[:40], ' '.join(str(d[k]) for k in ('reason', 'changedClass', 'changedAttribute', 'changedPseudo', 'changedId') if d.get(k)), s)] += 1
        print('3. why: elements restyled a second, element, reason, call stack')
        for k, n in C.most_common(top): print('   %7.0f  %s' % (n / span, k[:240]))
    return out

if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--index', default=os.path.join(ROOT, 'index.html')); ap.add_argument('--size', default='4k', choices=['4k', 'gate', 'small'])
    ap.add_argument('--glass', default='solid', choices=['glass', 'light', 'solid']); ap.add_argument('--secs', type=float, default=5)
    ap.add_argument('--settings', action='store_true', help='also open the Settings window'); ap.add_argument('--idle', action='store_true'); ap.add_argument('--why', action='store_true')
    ap.add_argument('--mouse', action='store_true', help='move the pointer near the Controls button the whole time (a user moving the mouse)')
    ap.add_argument('--keep', help='also write the raw trace here (opens in chrome://tracing or the Performance panel)')
    ap.add_argument('--read', help='read a kept trace instead of recording'); ap.add_argument('--eval', help='an experiment: run this code in the app (AudioLab.run) before recording, e.g. hide a panel to see what it costs'); ap.add_argument('--json', help='write the summary here')
    a = ap.parse_args()
    raw = open(a.read, 'rb').read() if a.read else record(a)
    if a.keep: open(a.keep, 'wb').write(raw)
    o = report(json.loads(raw)['traceEvents'], a.why)
    if a.json: json.dump(o, open(a.json, 'w'), indent=1)
