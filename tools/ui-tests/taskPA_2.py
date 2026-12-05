#!/usr/bin/env python3
# for: task PA 2
"""Task PA 2: the arrangement keeps the docks' heights (paDockH) instead of reading offsetHeight every frame: while playing no
   dock height is read again; the playhead and the view still move; when a dock changes size the arrangement is drawn with the
   new height (TY/BY equal the docks' offsetHeight, also when the change comes in the middle of playing); an edit while playing
   is drawn; nothing redraws while idle.
   python3 tools/ui-tests/taskPA_2.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
COUNT = """(()=>{const C=window.PAC={full:0,ph:0};const d=drawArr;drawArr=function(ph){if(ph)C.ph++;else C.full++;return d.apply(this,arguments)}})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof paDockH==='function'&&!!PADH.ro"), 'the change is in the page (paDockH, its ResizeObserver)')
    R(COUNT); R("ensureCtx();ctx.resume();const f=arrW/(16*4)/V.ppb;zoomAround(f,1,0,0);clampV();dirty=true")
    pg.wait_for_timeout(800)
    R("stop();setFollow(true,'center');pos=16;start()"); pg.wait_for_timeout(500)
    R("PAC.full=PAC.ph=0;window.PAX=V.x;window.PAN=PADH.n"); pg.wait_for_timeout(2000)
    c = J("{full:PAC.full,dx:V.x-PAX,n:PADH.n-PAN,pl:play.on}")
    ok(c['pl'] and c['dx'] > 0.5 and c['full'] > 5, 'playing: the view follows and frames are drawn', c)
    ok(c['n'] == 0, 'playing: no dock height is read again', c)
    H = "{TY,BY,t:document.getElementById('dockT').offsetHeight,b:document.getElementById('dockB').offsetHeight,AY}"
    h0 = J(H); ok(h0['TY'] == h0['t'] and h0['BY'] == h0['b'], 'the kept heights equal the docks', h0)
    # a dock changes size while playing: the next painted frame uses the new height
    R("document.getElementById('dockB').style.minHeight=(document.getElementById('dockB').offsetHeight+57)+'px'"); pg.wait_for_timeout(300)
    h1 = J(H); ok(h1['BY'] == h1['b'] and h1['b'] == h0['b'] + 57, 'bottom dock grows while playing: the arrangement uses it', h1)
    R("document.getElementById('dockT').style.minHeight=(document.getElementById('dockT').offsetHeight+31)+'px'"); pg.wait_for_timeout(300)
    h2 = J(H); ok(h2['TY'] == h2['t'] and h2['AY'] == h0['AY'] + 31, 'top dock grows: the arrangement moves down with it', h2)
    # the same change made inside an animation frame (after the arrangement drew): seen before the frame is painted
    R("window.PAR=null;requestAnimationFrame(()=>{const re=PADH.re;document.getElementById('dockB').style.minHeight='';requestAnimationFrame(()=>{window.PAR={re0:re,re:PADH.re,BY,b:document.getElementById('dockB').offsetHeight}})})")
    pg.wait_for_function("()=>AudioLab.run('window.PAR')", timeout=10000); r = J("window.PAR")
    ok(r['BY'] == r['b'], 'a change inside a frame: the kept height follows', r)
    R("document.getElementById('dockT').style.minHeight=''"); pg.wait_for_timeout(300)
    h3 = J(H); ok(h3['TY'] == h0['TY'] and h3['BY'] == h0['BY'], 'back to the old heights', h3)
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
    i0 = J("{full:PAC.full,ph:PAC.ph,n:PADH.n}"); pg.wait_for_timeout(1500); i1 = J("{full:PAC.full,ph:PAC.ph,n:PADH.n}")
    ok(i1 == i0, 'idle: nothing redraws the arrangement, no dock read', [i0, i1])
    errs = [x for x in logs if 'AudioContext' not in x and '404' not in x]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
