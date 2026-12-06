#!/usr/bin/env python3
# for: task PA 7
"""Task PA 7: Lead and Edge follow get Center's treatment. Pins: paFollowMoves() is true for Lead and for a chasing Edge
   (no scroll-tile copy while following); Edge follow moves the view while playing, the canvas offset (SUBPX) never exceeds
   PAFX.h device pixels, the playhead stays near 80 % of the view; with frames stepped at 240 Hz Edge draws fewer full frames
   than device pixels travelled; an edit while playing redraws; idle, nothing is redrawn on its own.
   python3 tools/ui-tests/taskPA_7.py [index.html] [out dir]"""

import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
COUNT = """(()=>{const C=window.PAC={full:0,ph:0,sub:0};const d=drawArr;drawArr=function(ph){if(ph)C.ph++;else C.full++;
 const q=(window.devicePixelRatio||1)*ZOOM;C.sub=Math.max(C.sub,Math.abs(SUBPX*q));return d.apply(this,arguments)}})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof paFollowX==='function'&&'chase' in PAFX&&'ex' in PAFX"), 'the change is in the page (PAFX.ex, PAFX.chase)')
    R(COUNT); R("ensureCtx();ctx.resume();const f=arrW/(16*4)/V.ppb;zoomAround(f,1,0,0);clampV();dirty=true")
    pg.wait_for_timeout(800)
    R("stop();setFollow(true,'lead');pos=16;start()"); pg.wait_for_timeout(800)
    ok(R("paFollowMoves()===true"), 'Lead follow while playing counts as following (no tile copy)')
    R("stop();setFollow(true,'edge');pos=96;V.x=Math.max(0,96-arrW/V.ppb*.85);clampV();dirty=true;start()"); pg.wait_for_timeout(1200)
    R("PAC.full=PAC.ph=PAC.sub=0;window.PAX=V.x;window.PAB=curDisp()"); pg.wait_for_timeout(2000)
    c = J("{full:PAC.full,sub:PAC.sub,h:PAFX.h,dx:V.x-PAX,db:curDisp()-PAB,pl:play.on,fm:paFollowMoves(),f:(curDisp()-V.x)/(arrW/V.ppb)}")
    ok(c['pl'] and c['dx'] > 0.5 and c['db'] > 0.5 and c['full'] > 3, 'Edge playing: the view follows, the playhead moves, frames are drawn', c)
    ok(c['fm'], 'a chasing Edge counts as following', c)
    ok(c['sub'] <= c['h'] + 1e-3, 'the canvas offset stays within PAFX.h device pixels', c)
    ok(0.7 < c['f'] < 0.95, 'the playhead sits near 80 % of the view, as before', c)
    h = J("(()=>{let full=0;const f=drawArr;drawArr=function(ph){if(!ph)full++;return f.apply(this,arguments)};const q=(window.devicePixelRatio||1)*ZOOM,x0=V.x;"
          "let t=performance.now();const e0=ctx.currentTime,p0=play.t0;for(let i=0;i<240;i++){t+=1000/240;play.t0=p0+(ctx.currentTime-e0)-i/240;frame0(t)}drawArr=f;return{full,px:(V.x-x0)*V.ppb*q}})()")
    ok(h['px'] > 20 and h['full'] < h['px'] * 0.7, '240 Hz Edge: about one full draw per 2.5 device pixels of travel (before: about every frame)', h)
    SUM = "(()=>{const g=arr.getContext('2d'),r=g.getImageData(0,0,arr.width,arr.height).data;let s=0;for(let i=0;i<r.length;i+=64)s+=r[i]+r[i+1]*3+r[i+2]*7;return s})()"
    R("window.PAE={t:S.tracks[0],c0:S.tracks[0].color}")
    a = J(SUM); R("PAE.t.color='#ff00ff';dirty=true"); pg.wait_for_timeout(300); a2 = J(SUM); R("PAE.t.color=PAE.c0;dirty=true")
    ok(a > 0 and a != a2, 'an edit while playing redraws the arrangement (a track colour)', [a, a2])
    R("stop();setFollow(true,'center')"); pg.wait_for_timeout(1500)
    ok(R("paFollowMoves()===false&&!isFinite(PAFX.ex)"), 'stopped: not following, the true view forgotten')
    i0 = J("{f:PAC.full,p:PAC.ph}"); pg.wait_for_timeout(1500); i1 = J("{f:PAC.full,p:PAC.ph}")
    ok(i1['f'] - i0['f'] <= 8 and i1['p'] - i0['p'] <= 8, 'idle: the arrangement is not redrawn on its own', [i0, i1])
    errs = [x for x in logs if 'AudioContext' not in x and '404' not in x]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
