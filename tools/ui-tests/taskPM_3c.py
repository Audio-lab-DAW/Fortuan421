#!/usr/bin/env python3
"""Task PM 3c: the pans' stereoscope keeps its strip list and measures a pan's geometry only when its box changed.
   Same pixels as the old per-draw width read (UI.pm3c=false), pans draw while playing, the list is rebuilt after the
   mixer is rebuilt, a resize measures again, the mixer still rests when stopped. python3 tools/ui-tests/taskPM_3c.py [index.html]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
VIS = "(()=>{for(const c of document.querySelectorAll('#mixWin .mx canvas'))CVIS.set(c,true);return 1})()"
SNAP = r"""(()=>{const w=document.getElementById('mixWin'),F=new Float32Array(40);for(let k=0;k<40;k++)F[k]=.2+.8*Math.abs(Math.sin(k*.7));const o=[];
  for(const p of w.querySelectorAll('.mx[data-id]:not(.master) .mxp')){if(!p._w9c)continue;w9PanDraw(p,F,'#d3e0ff',1);const c=p._w9c;if(!c.width){o.push('0');continue}
    const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let h=0,nz=0;for(let i=0;i<d.length;i++){h=(h*31+d[i])|0;if(d[i])nz=1}o.push(c.width+'x'+c.height+':'+h+':'+nz)}return o.join(',')})()"""
def wait_rest(pg, R, secs):
    for _ in range(int(secs * 2)):
        if R("PM3A.rest"): return True
        pg.wait_for_timeout(500)
    return False
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R("(()=>{UI.glassChecked=1;const w=document.getElementById('mixWin');if(!w||w.hidden)openMixer();return 1})()"); pg.wait_for_timeout(1500)
    ok(R("typeof PM3C==='object'&&typeof pm3cList==='function'"), 'PM 3c exists')
    s_new = R(SNAP); R("(()=>{UI.pm3c=false;return 1})()"); s_old = R(SNAP); R("(()=>{UI.pm3c=true;return 1})()")
    ok(s_new == s_old and ':1' in s_new, 'same pan pixels as the per-draw width read', [s_new[:80], s_old[:80]])
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    R(VIS); b0 = R("PM3C.builds"); pg.wait_for_timeout(2000); R(VIS)
    lit = R(r"""(()=>{let n=0;for(const c of document.querySelectorAll('#mixWin .mxp canvas.w9pf')){if(!c.width)continue;const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;for(let i=3;i<d.length;i+=4)if(d[i]){n++;break}}return n})()""")
    ok(lit > 0, 'playing: pans draw their stereo field', lit)
    ok(R("PM3C.builds") - b0 <= 1, 'playing: the strip list is kept, not rebuilt every pass', R("PM3C.builds") - b0)
    g0 = R("PM3C.gen"); R("(()=>{renderMixer();return 1})()"); pg.wait_for_timeout(600); R(VIS); pg.wait_for_timeout(600)
    ok(R("PM3C.gen") > g0 and R("PM3C.L.every(e=>e[0].isConnected)"), 'a rebuilt mixer rebuilds the list')
    q0 = R("PM3C.geo"); R("(()=>{const w=document.getElementById('mixWin');w._pm3cw=w.style.width;w.style.width=(w.offsetWidth+120)+'px';UI.mxs=Object.assign({},UI.mxs||{},{w:(mxsO().w||96)+16});mxsApply();return 1})()")
    pg.wait_for_timeout(1200); R(VIS); pg.wait_for_timeout(800)
    ok(R("PM3C.geo") > q0 or R("PM3C.gen") > g0, 'a resize measures the pans again', R("PM3C.geo") - q0)
    R("(()=>{UI.mxs=Object.assign({},UI.mxs,{w:MXSD.w});mxsApply();const w=document.getElementById('mixWin');w.style.width=w._pm3cw||'';return 1})()")
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()")
    ok(wait_rest(pg, R, 120), 'stopped: the mixer still comes to rest')
    d0 = R("PM3A.draws"); pg.wait_for_timeout(2000)
    ok(R("PM3A.draws") == d0, 'at rest: nothing draws', R("PM3A.draws") - d0)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
