#!/usr/bin/env python3
"""Task PFZ: what one action costs, headless. python3 tools/perf/pfz/pfz_act.py index.html [size] [UI json] [--prof] [--acts a,b]
Per action: script / style / layout ms and counts (CDP Performance metrics), the frames over 50 ms after it, with --prof the top self-time functions."""
import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pfz_h import open_app, run
from playwright.sync_api import sync_playwright
ACTS = {
 'mixer open': "openMixer()",
 'mixer close': "document.getElementById('mixWin').hidden=true;try{closeMixer()}catch(e){}",
 'mixer open 2': "openMixer()",
 'mixer close 2': "document.getElementById('mixWin').hidden=true;try{closeMixer()}catch(e){}",
 'add track': "window.__nt=mkTrack('inst','pluck','Bench new track','#88ccff');pushUndo();S.tracks.splice(12,0,__nt);selectTrack(__nt.id);changed(true)",
 'delete track': "pushUndo();S.tracks=S.tracks.filter(x=>x!==__nt);if(selT===__nt.id)selT=S.tracks[3].id;changed(true)",
 'select track': "selectTrack(S.tracks[5].id)",
}
def metrics(cdp):
    m = {x['name']: x['value'] for x in cdp.send('Performance.getMetrics')['metrics']}
    return {k: m[k] for k in ('ScriptDuration', 'RecalcStyleDuration', 'LayoutDuration', 'RecalcStyleCount', 'LayoutCount', 'TaskDuration')}
def main():
    a = [x for x in sys.argv[1:] if not x.startswith('--')]; prof = '--prof' in sys.argv
    acts = None
    for x in sys.argv:
        if x.startswith('--acts='): acts = x[7:].split(',')
    idx = a[0]; size = a[1] if len(a) > 1 else 'heavy'; ui = a[2] if len(a) > 2 else None
    with sync_playwright() as pw:
        b, pg, errs = open_app(pw, idx, size=size, ui=ui)
        cdp = pg.context.new_cdp_session(pg); cdp.send('Performance.enable')
        if prof: cdp.send('Profiler.enable'); cdp.send('Profiler.setSamplingInterval', {'interval': 200})
        run(pg, "BGR_HOOKS.play(true,true);window.__FR=[];(function f(t){window.__FR.push(performance.now());AO.nraf(f)})();__R(1)"); pg.wait_for_timeout(4000)
        for name, code in ACTS.items():
            if acts and name not in acts: continue
            m0 = metrics(cdp)
            if prof: cdp.send('Profiler.start')
            r = run(pg, "(async()=>{const t0=performance.now();window.__FR.length=0;try{%s}catch(e){return __R('ERR '+e)}const t1=performance.now();await new Promise(r=>AO.nst(r,2500));const F=window.__FR.filter(t=>t>=t0),iv=[];let p=t0;for(const t of F){iv.push(t-p);p=t}__R({sync:t1-t0,first:iv.slice(0,6).map(v=>Math.round(v)),over100:iv.filter(v=>v>100).map(v=>Math.round(v)),n:iv.length,el:document.querySelectorAll('*').length})})()" % code)
            m1 = metrics(cdp)
            d = {k: (round((m1[k] - m0[k]) * 1000) if 'Duration' in k else int(m1[k] - m0[k])) for k in m0}
            print('==', name, json.dumps(r)); print('   ', json.dumps(d))
            if prof:
                P = cdp.send('Profiler.stop')['profile']; self = {}; dt = P['timeDeltas']; ids = P['samples']; nodes = {n['id']: n for n in P['nodes']}
                par = {}
                for n in P['nodes']:
                    for c in n.get('children', []): par[c] = n['id']
                nm = lambda n: '%s:%d' % (n['callFrame']['functionName'] or '(anon)', n['callFrame']['lineNumber'] + 1)
                for i, t in zip(ids, dt):
                    n = nodes[i]; k = nm(n)
                    if n['callFrame']['lineNumber'] < 0 and i in par and not k.startswith('('):  # a browser function: name who called it
                        q = nodes[par[i]]; k += ' < ' + nm(q)
                        if par[i] in par: k += ' < ' + nm(nodes[par[par[i]]])
                    self[k] = self.get(k, 0) + t
                for k, v in sorted(self.items(), key=lambda x: -x[1])[:28]: print('      %7.1f ms  %s' % (v / 1000, k))
        print('errs', errs[:3]); b.close()
main()
