#!/usr/bin/env python3
"""Task DBX (Ilja, 17 Dec 2026): a lit dial screen only on main dials and on a dial that stands alone; the rest are plain dials.
   Compressor: Ratio (main, wider screen) and Mix boxed, the others plain. Sample Delay: its single dial keeps its screen. Particle FM: no value
   under a dial covers the wave menus. UI.dbxX=false: every dial boxed again.
   python3 tools/ui-tests/taskDBX.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
# for: task DBX
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
FX = "(()=>{S.tracks.length=0;const t=mkTrack('audio');t.fx.push(mkFx('%s'));S.tracks.push(t);selT=t.id;changed(true);renderFx();return 1})()"
IN = "(()=>{S.tracks.length=0;const t=mkTrack('inst','%s');S.tracks.push(t);selT=t.id;changed(true);renderFx();return 1})()"
Q = """()=>{const o={box:[],plain:[],main:[]};for(const k of document.querySelectorAll('#fxin .dev[data-d=fx] .kn,#fxin .dev[data-d=inst] .kn')){if(!k.querySelector(':scope>svg')||k.offsetWidth<4)continue;
  const id=(k.dataset.c||'').split(':').pop();(k.querySelector(':scope>.krwR')?o.box:o.plain).push(id);if(k.classList.contains('dbxM'))o.main.push(id)}return o}"""
OV = """()=>{const out=[];for(const k of document.querySelectorAll('#fxin .dev[data-d=inst] .kn')){const op=k.querySelector(':scope>output');if(!op||k.offsetWidth<4)continue;const g=document.createRange();g.selectNodeContents(op);const a=g.getBoundingClientRect();
  for(const e of k.parentElement.querySelectorAll('select,button')){const b=e.getBoundingClientRect();if(Math.min(a.right,b.right)-Math.max(a.left,b.left)>1.5&&Math.min(a.bottom,b.bottom)-Math.max(a.top,b.top)>1.5)out.push((k.dataset.c||'')+' / '+e.textContent.trim().slice(0,12))}}return out}"""
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    b, pg, logs, R = boot(p)
    R(FX % 'comp'); pg.wait_for_timeout(800); a = pg.evaluate(Q)
    ok(sorted(a['box']) == ['mix', 'ratio'], 'Compressor: only Ratio and Mix have a screen', a)
    ok(a['main'] == ['ratio'], 'Compressor: Ratio is the main dial', a['main'])
    ok(len(a['plain']) == 5, 'Compressor: the other five dials are plain', a['plain'])
    R(FX % 'sdly'); pg.wait_for_timeout(800); a = pg.evaluate(Q)
    ok(a['box'] == ['ms'] and not a['plain'], 'Sample Delay: the single dial keeps its screen', a)
    R(IN % 'vfm'); pg.wait_for_timeout(900); o = pg.evaluate(OV)
    ok(not o, 'Particle FM: no value covers a menu or button under its dial', o)
    R("UI.dbxX=false;KRW_HOOKS.off(false)"); R(FX % 'comp'); pg.wait_for_timeout(800); a = pg.evaluate(Q)
    ok(len(a['box']) == 7 and not a['plain'], 'UI.dbxX=false: every dial boxed again', a)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
