#!/usr/bin/env python3
"""Task PX 2f: the performance report names the anonymous animation-frame callbacks.
Before: the Mac's report (21:47, mixer + Settings open, playing) has 'unnamed (own animation frame) 0.71 ms a frame' in 'other':
one-shot callbacks written as arrow functions (requestAnimationFrame(()=>{...})), so nobody can tell which one. The cloud never
shows it (raf_census.py --play finds no anonymous loop there), so it is something only the native app or the Mac runs.
Now: only WHILE A REPORT RECORDS (LTP.rec), an anonymous callback gets a name from its source: the first function it calls
('anon: lfFoldPaint'), so the next report says where those 0.71 ms go. Nothing changes when no report records.
Re-runnable:  python3 tools/perf/px/px2f_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2f)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxAnonTag', 'PXAN'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
# the recorder's naming wrapper (it reads cb.name), which this one wraps from outside
need = "const nm=cb.name==='frame'?'frame loop (rest)':(cb.name||'unnamed')+' (own animation frame)';"
assert s.count(need) == 1, 'anchor moved: the recorder names animation frames'
a = "{const _st=pxStat;pxStat=function(){const r=_st();r.soon=PXQ.ran;r.soonNow=PXQ.now;return r};PX_HOOKS.stat=pxStat}\n"
assert s.count(a) == 1, 'anchor: end of PX 2e'
blk = r"""/* ===== (task PX 2f) the report names anonymous animation-frame callbacks (see tools/perf/px/px2f_edit.py): only while a report
   records (LTP.rec), an arrow function given to requestAnimationFrame is named after the first function it calls ('anon: lfFoldPaint'),
   so 'unnamed (own animation frame)' in the report says who it is. No recording: nothing happens. ===== */
const PXAN={skip:new Set(['if','for','while','switch','try','catch','function','return','requestAnimationFrame','cancelAnimationFrame','setTimeout','clearTimeout','Math','querySelector','querySelectorAll','getElementById','closest','contains','apply','call','max','min','round','floor','abs','Number','String','Boolean','parseFloat','isConnected','forEach','push','get','set','has','add','delete'])};
function pxAnonTag(cb){try{const src=String(cb).slice(0,400),re=/([A-Za-z_$][\w$]*)\s*\(/g;let m;while((m=re.exec(src))){if(!PXAN.skip.has(m[1])&&m[1].length>2)return'anon: '+m[1]}}catch(e){}return'anon'}
{const _r=window.requestAnimationFrame;window.requestAnimationFrame=function(cb){if(typeof cb==='function'&&!cb.name&&typeof LTP!=='undefined'&&LTP.rec){try{Object.defineProperty(cb,'name',{value:pxAnonTag(cb),configurable:true})}catch(e){}}return _r.call(window,cb)}}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
