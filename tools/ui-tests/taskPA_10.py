#!/usr/bin/env python3
# for: task PA 10
"""Task PA 10: while the scroll tiles redraw only some rectangles, drawArr skips the clips outside them (PACR, paVis).
   Pins: scrolling with follow off and tiles on makes shift frames and skips clips there; PACR is null outside a draw and on
   full draws; an edit of one clip (mute) redraws that clip's pixels; idle, nothing is redrawn on its own.
   python3 tools/ui-tests/taskPA_10.py [index.html] [out dir]"""

import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
COUNT = """(()=>{const C=window.PAC={full:0,ph:0,skip:0,hit:0,pacrFull:0};const d=drawArr;drawArr=function(ph){if(ph)C.ph++;else C.full++;return d.apply(this,arguments)};
 const v=paVis;paVis=function(){const r=v.apply(this,arguments);if(r)C.hit++;else C.skip++;return r};
 const u=uvPrep;uvPrep=function(){const r=u.apply(this,arguments);if(!r&&PACR)C.pacrFull++;return r}})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof paVis==='function'&&'PACR' in window&&PACR===null"), 'the change is in the page (paVis, PACR null at rest)')
    nc = J("(()=>{let n=0;S.tracks.forEach(t=>{if(t.kind==='group'||t.kind==='return')return;const c0=t.clips.find(c=>c.notes);if(!c0)return;for(let k=0;k<16;k++){const c=JSON.parse(JSON.stringify(c0));c.id='pa10_'+t.id+'_'+k;c.start=4+k*4;c.len=2;c.off=0;t.clips.push(c);n++}});dirty=true;return n})()")
    ok(nc > 20, 'short clips added for the test', nc)
    R(COUNT); R("ensureCtx();ctx.resume();UVT.on=true;const f=arrW/(16*4)/V.ppb;zoomAround(f,1,0,0);clampV();V.x=8;dirty=true")
    pg.wait_for_timeout(800)
    R("UI.follow=false;pos=0;start();const r=arr.getBoundingClientRect(),cx=r.left+r.width*.6,cy=r.top+r.height*.4;let k=0;window.PAI=setInterval(()=>{k++;arr.dispatchEvent(new WheelEvent('wheel',{deltaX:(k>>5)%2?-6:6,deltaY:0,clientX:cx,clientY:cy,bubbles:true,cancelable:true,deltaMode:0}))},16)")
    R("UVT.n.shift=0"); pg.wait_for_timeout(3000); R("clearInterval(PAI)")
    c = J("{shift:UVT.n.shift,skip:PAC.skip,hit:PAC.hit,full:PAC.full,pf:PAC.pacrFull,pacr:PACR}")
    ok(c['shift'] >= 2, 'scrolling with tiles on makes shift frames', c)
    ok(c['skip'] > 0 and c['hit'] > 0, 'clips outside the redrawn rectangles are skipped, the ones inside drawn', c)
    ok(c['pacr'] is None and c['pf'] == 0, 'PACR is null outside a draw and on full draws', c)
    R("stop()"); pg.wait_for_timeout(1500)
    ed = J("""(()=>{let ti=-1,cl=null;const w=arr.width/((window.devicePixelRatio||1)*ZOOM);S.tracks.forEach((t,i)=>{if(cl||HIDT.has(t))return;for(const c of t.clips){const G=clipGeom(i,c);if(G.x>X0+40&&G.x+G.w<w-40&&G.y>AY&&G.w>20){ti=i;cl=c;break}}});
      if(!cl)return{ok:false};const G=clipGeom(ti,cl),q=(window.devicePixelRatio||1)*ZOOM,g=arr.getContext('2d');window.PAG={c:cl,x:Math.round((G.x+G.w/2)*q),y:Math.round((G.y+G.h/2)*q),w:Math.round(G.w*q/3),h:Math.round(G.h*q/3)};return{ok:true}})()""")
    ok(ed['ok'], 'a clip in view to edit', ed)
    SUM = "(()=>{const g=arr.getContext('2d'),r=g.getImageData(PAG.x-PAG.w/2,PAG.y-PAG.h/2,PAG.w,PAG.h).data;let s=0;for(let i=0;i<r.length;i+=16)s+=r[i]+r[i+1]*3+r[i+2]*7;return s})()"
    print(J("PAG.x+','+PAG.y+','+PAG.w+','+PAG.h"))
    a = J(SUM); R("PAG.c.mute=!PAG.c.mute;dirty=true"); pg.wait_for_timeout(400); a2 = J(SUM); R("PAG.c.mute=!PAG.c.mute;dirty=true"); pg.wait_for_timeout(400); a3 = J(SUM)
    ok(a != a2 and a == a3, 'an edit of one clip redraws its pixels, undone it looks as before', [a, a2, a3])
    i0 = J("{f:PAC.full,p:PAC.ph}"); pg.wait_for_timeout(1500); i1 = J("{f:PAC.full,p:PAC.ph}")
    ok(i1['f'] - i0['f'] <= 8 and i1['p'] - i0['p'] <= 8, 'idle: the arrangement is not redrawn on its own', [i0, i1])
    errs = [x for x in logs if 'AudioContext' not in x and '404' not in x]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
