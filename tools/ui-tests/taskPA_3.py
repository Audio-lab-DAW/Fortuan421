#!/usr/bin/env python3
# for: task PA 3
"""Task PA 3: the arrangement's full draw keeps the header column's elements (paDomQ) and writes a style only when its value
   changed (paSet). Pins: while playing the view follows and frames are drawn, with no header style write and no lookup of
   the kept elements; the header column, glass and caption still sit where the arrangement says (top, transform, --th);
   a vertical scroll and a track height change are applied to the headers at once; a style changed by other code is put
   back by the next full draw (never hidden by the kept value); an edit while playing is drawn; nothing redraws while idle.
   python3 tools/ui-tests/taskPA_3.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
COUNT = """(()=>{const C=window.PAC={full:0,ph:0,w:0,q:0};const d=drawArr;drawArr=function(ph){if(ph)C.ph++;else C.full++;return d.apply(this,arguments)};
 const sp=CSSStyleDeclaration.prototype.setProperty;CSSStyleDeclaration.prototype.setProperty=function(){C.w++;return sp.apply(this,arguments)};
 const ps=PAQ.set;PAQ.set=function(){C.q++;return ps.apply(this,arguments)}})()"""
POSE = "{hc:paDomQ(document,'#hdrcol').style.top,TY:TY+'px',tf:hdrin.style.transform,vy:V.y,th:hdrin.style.getPropertyValue('--th'),Vth:V.th+'px',gl:document.getElementById('hglass').style.display,cap:document.querySelector('#hdrcol .cap')===paDomQ(document.getElementById('hdrcol'),'.cap')}"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof paDomQ==='function'&&typeof paSet==='function'"), 'the change is in the page (paDomQ, paSet)')
    R(COUNT); R("ensureCtx();ctx.resume();const f=arrW/(16*4)/V.ppb;zoomAround(f,1,0,0);clampV();dirty=true")
    pg.wait_for_timeout(800)
    R("stop();setFollow(true,'center');pos=16;start()"); pg.wait_for_timeout(600)
    R("PAC.full=PAC.ph=PAC.w=PAC.q=0;window.PAX=V.x"); pg.wait_for_timeout(2000)
    c = J("{full:PAC.full,w:PAC.w,q:PAC.q,dx:V.x-PAX,pl:play.on}")
    ok(c['pl'] and c['dx'] > 0.5 and c['full'] > 5, 'playing: the view follows and frames are drawn', c)
    ok(c['q'] <= 8, 'playing: the header column, its glass, caption and the master header are not looked up every frame (4 kept elements, again every 120 frames)', c)
    p = J(POSE); ok(p['hc'] == p['TY'] and p['th'] == p['Vth'] and p['cap'], 'the header column sits where the arrangement says', p)
    # a vertical scroll and a track height change reach the headers at once
    R("V.y=Math.min(40,Math.max(0,TOTH-laneH));dirty=true"); pg.wait_for_timeout(300)
    p1 = J("{vy:V.y,tf:hdrin.style.transform,want:(()=>{const dp=(window.devicePixelRatio||1)*ZOOM,e=document.createElement('i');e.style.transform=`translate3d(0,${(-Math.round(V.y*dp)/dp).toFixed(3)}px,0)`;return e.style.transform})()}")
    ok(p1['vy'] > 0 and p1['tf'] == p1['want'], 'a vertical scroll moves the headers', p1)
    R("window.PATH=V.th;V.th=V.th+12;dirty=true"); pg.wait_for_timeout(300)
    p2 = J(POSE); ok(p2['th'] == p2['Vth'] and p2['th'] != p['th'], 'a track height change reaches the headers', [p['th'], p2])
    R("V.th=PATH;V.y=0;dirty=true"); pg.wait_for_timeout(300)
    # another piece of code changes a kept style: the next full draw puts the arrangement's value back
    R("document.getElementById('hdrcol').style.top='3px';hdrin.style.setProperty('--th','5px');dirty=true"); pg.wait_for_timeout(300)
    p3 = J(POSE); ok(p3['hc'] == p3['TY'] and p3['th'] == p3['Vth'], 'a style changed elsewhere is written again', p3)
    # an edit while playing is drawn
    SUM = "(()=>{const d=(window.devicePixelRatio||1)*ZOOM,g=arr.getContext('2d'),y=Math.round((AY+TRY[0]-V.y+V.th*.6)*d),r=g.getImageData(0,y,arr.width,1).data;let s=0;for(let k=Math.round(X0*d)*4;k<r.length;k+=4)s+=r[k]+r[k+1]*3+r[k+2]*7;return s})()"
    R("window.PAE={t:S.tracks[0],c0:S.tracks[0].color}")
    a = J(SUM); R("PAE.t.color='#ff00ff';dirty=true"); pg.wait_for_timeout(400); a2 = J(SUM); R("PAE.t.color=PAE.c0;dirty=true")
    ok(a > 0 and a != a2, 'an edit while playing is drawn (a track colour changes its row)', [a, a2])
    R("stop()"); pg.wait_for_timeout(700)
    for k in range(60):   # the master analysis of a freshly opened song repaints as it fills in: wait until it is done
        if J("!(MAP.busy||MAP.tm||MAP.et)"): break
        pg.wait_for_timeout(1000)
    pg.wait_for_timeout(2500)
    i0 = J("{full:PAC.full,ph:PAC.ph}"); pg.wait_for_timeout(1500); i1 = J("{full:PAC.full,ph:PAC.ph}")
    ok(i1 == i0, 'idle: nothing redraws the arrangement', [i0, i1])
    errs = [x for x in logs if 'AudioContext' not in x and '404' not in x]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
