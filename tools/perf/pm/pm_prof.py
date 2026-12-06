#!/usr/bin/env python3
"""Task PM: CPU profile of the harness's setup (Fractals, mixer and devices open), time UNDER a root function, in ms a SECOND.
  python3 tools/perf/pm/pm_prof.py INDEX.html --root drawMixer [--phase idle|playing] [--size 4k] [--secs 8] [--wait 4.5] [--top 25]
Prints: ms a second whose stack holds the root (any frame named root), and the functions under it by self time and by
inclusive time. --ab OLD NEW: both files, interleaved rounds (--rounds), root totals only."""
import sys, os, argparse, json, statistics as stt, collections
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright

# --nb: a stand-in 421Thalamus (task PM 4b): the native engine stub of tools/perf/pw/pw_census.py, NBE.on, and 60 meter lines a
# second into nbMIn (800 stereo frames of tones and noise each, the master's peaks), so the analysers read the engine's samples.
NBFEED = """window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},
 cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}};
 NBE.on=NBE.ready=true;let g=0;setInterval(()=>{let b='';for(let i=0;i<800;i++,g++){const t=g/48000,l=Math.round((.3*Math.sin(2*Math.PI*110*t)+.2*Math.sin(2*Math.PI*1234.5*t)+.05*(Math.random()-.5))*32767),r=Math.round((.25*Math.sin(2*Math.PI*220*t)+.04*(Math.random()-.5))*32767);
 b+=String.fromCharCode(l&255,(l>>8)&255,r&255,(r>>8)&255)}nbMIn({s:btoa(b),m:[.5,.45,.2,.18,.6],sr:48000,playing:true})},1000/60)"""

def run(pw, idx, a):
    from alsong import alsong
    s = fb.SIZES[a.size]; src = open(idx, encoding='utf-8').read()
    b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    try:
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
        pg = cx.new_page(); pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, '..', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=16, glass=a.glass))
        pg.evaluate('b=>__PX.play(b)', 16); pg.wait_for_timeout(2500)
        if a.phase == 'idle': pg.evaluate('__PX.stop()'); pg.wait_for_timeout(int(a.wait * 1000))
        if a.nb: pg.evaluate('c=>{AudioLab.run(c)}', NBFEED); pg.wait_for_timeout(1500)
        cdp = cx.new_cdp_session(pg); cdp.send('Profiler.enable'); cdp.send('Profiler.setSamplingInterval', {'interval': 200}); cdp.send('Profiler.start')
        pg.wait_for_timeout(int(a.secs * 1000)); prof = cdp.send('Profiler.stop')['profile']
        st = pg.evaluate("c=>{try{return AudioLab.run(c)}catch(e){return null}}", "typeof PM3A==='object'?JSON.stringify(Object.assign({},PM3A,{mxv:0,sig:0})):''")
        return prof, st
    finally: b.close()

CALLERS = None; CALL = collections.Counter()
def under(prof, roots, secs):
    N = {n['id']: n for n in prof['nodes']}; par = {}
    for n in prof['nodes']:
        for c in n.get('children', []): par[c] = n['id']
    dt = collections.Counter()
    for sid, d in zip(prof['samples'], prof['timeDeltas']): dt[sid] += d / 1000.0
    tot = 0.0; selfT = collections.Counter(); incT = collections.Counter()
    for nid, ms in dt.items():
        chain = []; x = nid
        while x is not None: chain.append(N[x]['callFrame']); x = par.get(x)
        names = [c['functionName'] for c in chain]
        if not any(r in names for r in roots): continue
        tot += ms; f = chain[0]; selfT['%s:%d' % (f['functionName'] or '?', f['lineNumber'] + 1)] += ms
        if CALLERS and f['functionName'] == CALLERS and len(chain) > 1: CALL[' < '.join('%s:%d' % (c['functionName'] or '?', c['lineNumber'] + 1) for c in chain[1:4])] += ms / secs
        seen = set()
        for c in chain:
            k = '%s:%d' % (c['functionName'] or '?', c['lineNumber'] + 1)
            if c['functionName'] in roots: break
            if k not in seen: seen.add(k); incT[k] += ms
    return tot / secs, {k: v / secs for k, v in selfT.items()}, {k: v / secs for k, v in incT.items()}

ap = argparse.ArgumentParser(); ap.add_argument('index', nargs='?', default='index.html'); ap.add_argument('--root', default='drawMixer')
ap.add_argument('--phase', default='idle'); ap.add_argument('--size', default='4k'); ap.add_argument('--secs', type=float, default=8)
ap.add_argument('--wait', type=float, default=4.5); ap.add_argument('--top', type=int, default=25); ap.add_argument('--glass', default='solid')
ap.add_argument('--callers', help='also list who calls this function (self time by its three callers)'); ap.add_argument('--ab', nargs=2); ap.add_argument('--rounds', type=int, default=2)
ap.add_argument('--nb', action='store_true', help='stand-in 421Thalamus feeding the meters (the Mac case)')
a = ap.parse_args(); roots = a.root.split(','); CALLERS = a.callers; CALL = collections.Counter()
with sync_playwright() as pw:
    if a.ab:
        R = collections.defaultdict(list)
        for r in range(a.rounds):
            for tag, f in ((('old', a.ab[0]), ('new', a.ab[1])) if r % 2 == 0 else (('new', a.ab[1]), ('old', a.ab[0]))):
                p, st = run(pw, f, a); t, _, _ = under(p, roots, a.secs); R[tag].append(t); print('round', r, tag, '%.2f ms a second' % t, st or '', flush=True)
        o, n = stt.mean(R['old']), stt.mean(R['new'])
        print('%s %s %s: old %.2f  new %.2f ms a second (%+.0f %%)' % (a.size, a.phase, a.root, o, n, (n - o) / o * 100 if o else 0))
    else:
        p, st = run(pw, a.index, a); t, sf, inc = under(p, roots, a.secs)
        print('%s %s under %s: %.2f ms a second' % (a.size, a.phase, a.root, t), st or '')
        print('self:'); [print('  %7.2f  %s' % (v, k)) for k, v in sorted(sf.items(), key=lambda x: -x[1])[:a.top]]
        print('inclusive:'); [print('  %7.2f  %s' % (v, k)) for k, v in sorted(inc.items(), key=lambda x: -x[1])[:a.top]]
        if CALLERS: print('callers of %s:' % CALLERS); [print('  %7.2f  %s' % (v, k)) for k, v in CALL.most_common(a.top)]
