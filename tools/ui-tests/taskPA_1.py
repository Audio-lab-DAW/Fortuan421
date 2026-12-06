#!/usr/bin/env python3
# for: task PA 1
"""Task PA 1: while the view follows the playhead in Center, Stay or Lead, the arrangement neither prepares scroll tiles nor copies
   the whole canvas into the kept copy (uvKeep) every frame; the playhead and the view still move and every frame is drawn;
   a scroll after playing still uses the scroll tiles (Lead moved into paFollowMoves in task PA 7); an edit while playing is drawn;
   nothing redraws while idle. The scroll tiles are switched on as on a computer with a graphics card (UVT.on=true).
   python3 tools/ui-tests/taskPA_1.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
COUNT = """(()=>{const C=window.PAC={keep:0,full:0,ph:0};const k=uvKeep;uvKeep=function(){C.keep++;return k.apply(this,arguments)};
  const d=drawArr;drawArr=function(ph){if(ph)C.ph++;else C.full++;return d.apply(this,arguments)}})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof paFollowMoves==='function'"), 'the change is in the page (paFollowMoves)')
    R(COUNT); R("UVT.on=true;ensureCtx();ctx.resume();const f=arrW/(16*4)/V.ppb;zoomAround(f,1,0,0);clampV();dirty=true")
    pg.wait_for_timeout(800)
    def play(mode, sec=2.0, beat=16):
        R("stop();setFollow(true,'%s');pos=%d;start()" % (mode, beat)); pg.wait_for_timeout(500)
        R("PAC.keep=PAC.full=PAC.ph=0;window.PAX=V.x"); pg.wait_for_timeout(int(sec * 1000)); r = J("{keep:PAC.keep,full:PAC.full,ph:PAC.ph,dx:V.x-PAX,why:UVT.why,pl:play.on,fr:FRN}"); return r
    c = play('center')
    ok(c['pl'] and c['dx'] > 0.5, 'Center: playing, the view follows the playhead', c)
    ok(c['full'] > 5, 'Center: every moving frame is drawn', c['full'])
    ok(c['keep'] == 0 and c['why'] == 'follow', 'Center: no kept copy and no tile preparation while following', c)
    s = play('stay')
    ok(s['keep'] == 0 and s['full'] > 5, 'Stay: no kept copy either, frames drawn', s)
    # an edit while following is drawn: a track whose clip lies across the middle of the view changes colour -> its row's pixels change
    R("stop();setFollow(true,'center');pos=16;start()"); pg.wait_for_timeout(600)
    SUM = "(()=>{const d=(window.devicePixelRatio||1)*ZOOM,g=arr.getContext('2d'),y=Math.round((AY+TRY[PAE.i]-V.y+V.th*.6)*d),r=g.getImageData(0,y,arr.width,1).data;let s=0;for(let k=Math.round(X0*d)*4;k<r.length;k+=4)s+=r[k]+r[k+1]*3+r[k+2]*7;return s})()"
    fi = J("(()=>{const m=V.x+arrW/V.ppb/2;for(let i=0;i<S.tracks.length;i++){const t=S.tracks[i],y=AY+TRY[i]-V.y;if(HIDT.has(t)||y<AY||y+V.th>arr.height/((window.devicePixelRatio||1)*ZOOM))continue;if(t.clips.some(c=>c.start<m-1&&c.start+c.len>m+1)){window.PAE={t,i,c0:t.color};return i}}return -1})()")
    if fi < 0: R('window.PAE={i:0,t:S.tracks[0],c0:S.tracks[0].color}')
    a = J(SUM); R("PAE.t.color='#ff00ff';dirty=true"); pg.wait_for_timeout(400); a2 = J(SUM); R("PAE.t.color=PAE.c0;dirty=true")
    ok(a > 0 and a != a2, 'an edit while following is drawn (a track colour changes its row)', [a, a2])
    # task PA 7 (v0.782) extended paFollowMoves() to Lead and chasing Edge too: Lead now skips tile prep and uvKeep like Center/Stay
    l = play('lead')
    ok(l['pl'] and l['dx'] > 0.5 and l['keep'] == 0 and l['why'] == 'follow' and l['full'] > 5,
       'Lead: no kept copy and no tile preparation while following (since task PA 7)', l)
    # after playing: a scroll uses the tiles again (one full frame keeps a copy, then shifts)
    R("stop()"); pg.wait_for_timeout(700)
    sh = J("(()=>{UVT.force=0;return 1})()")
    modes = []
    for k in range(6):
        R("V.x+=0.5;clampV();dirty=true"); pg.wait_for_timeout(120); modes.append(J("UVT.last.mode"))
    ok('shift' in modes, 'after playing, scrolling uses the scroll tiles again', modes)
    for k in range(60):   # the master analysis of a freshly opened song repaints as it fills in: wait until it is done
        if J("!(MAP.busy||MAP.tm||MAP.et)"): break
        pg.wait_for_timeout(1000)
    pg.wait_for_timeout(2500)
    i0 = J("{full:PAC.full,ph:PAC.ph}"); pg.wait_for_timeout(1500); i1 = J("{full:PAC.full,ph:PAC.ph}")
    ok(i1['full'] == i0['full'] and i1['ph'] == i0['ph'], 'idle: nothing redraws the arrangement', [i0, i1])
    errs = [x for x in logs if 'AudioContext' not in x and '404' not in x]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
