#!/usr/bin/env python3
# for: task PA 5
"""Task PA 5: the overview (Map) while following. Pins: a frame dirty only because following moved the view leaves the Map
   as it is while its playhead and view frame moved under one device pixel (paMapSkip), never once they moved more or when
   anything else marked the frame dirty; while playing with follow the Map is still drawn at least about 30 times a second
   (or every frame when frames are slower) and its playhead follows; an edit while playing redraws the Map at once;
   idle, the Map is not redrawn on its own.   python3 tools/ui-tests/taskPA_5.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
COUNT = """(()=>{const C=window.PAC={map:0,arr:0};const d=drawArr;drawArr=function(){C.arr++;return d.apply(this,arguments)};
 const m=drawMap;drawMap=function(){C.map++;return m.apply(this,arguments)}})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof paMapSkip==='function'&&typeof PAMAP==='object'"), 'the change is in the page (paMapSkip, PAMAP)')
    R(COUNT); R("ensureCtx();ctx.resume();const f=arrW/(16*4)/V.ppb;zoomAround(f,1,0,0);clampV();dirty=true")
    pg.wait_for_timeout(800)
    R("stop();setFollow(true,'center');pos=16;start()"); pg.wait_for_timeout(800)
    R("PAC.map=PAC.arr=0;window.PAX=V.x;window.PAB=PAMAP.b"); pg.wait_for_timeout(2000)
    c = J("{map:PAC.map,arr:PAC.arr,dx:V.x-PAX,db:PAMAP.b-PAB,pl:play.on}")
    ok(c['pl'] and c['dx'] > 0.5 and c['arr'] > 5, 'playing: the view follows and frames are drawn', c)
    ok(c['map'] >= min(c['arr'], 60) * 0.8 and c['db'] > 0.5, 'playing: the Map is drawn at least ~30 times a second (or every frame) and its playhead follows', c)
    # an edit while playing is drawn on the Map at once
    SUM = "(()=>{const g=map.getContext('2d'),r=g.getImageData(0,0,map.width,map.height).data;let s=0;for(let i=0;i<r.length;i+=16)s+=r[i]+r[i+1]*3+r[i+2]*7;return s})()"
    R("window.PAE={t:S.tracks[0],c0:S.tracks[0].color}")
    a = J(SUM); R("PAE.t.color='#ff00ff';dirty=true"); pg.wait_for_timeout(300); a2 = J(SUM); R("PAE.t.color=PAE.c0;dirty=true")
    ok(a > 0 and a != a2, 'an edit while playing is drawn on the Map (a track colour)', [a, a2])
    R("stop()"); pg.wait_for_timeout(700)
    for i in range(60):
        if J("!(MAP.busy||MAP.tm||MAP.et)"): break
        pg.wait_for_timeout(1000)
    pg.wait_for_timeout(2500)
    i0 = J("{a:PAC.arr,m:PAC.map}"); pg.wait_for_timeout(1500); i1 = J("{a:PAC.arr,m:PAC.map}")
    # (the arrangement itself is pinned idle by taskPA_3; after this test's steps the page keeps a few full draws a second on main too)
    ok(i1['m'] - i0['m'] <= i1['a'] - i0['a'], 'idle: the Map is never redrawn on its own', [i0, i1])
    # the decision itself (stopped, after the idle check)
    k = J("(()=>{const d=(window.devicePixelRatio||1)*ZOOM,lim=mapLen()/(map.width/d)/d;drawMap(false);const r={};PAMAP.fo=true;"
          "r.same=paMapSkip();PAMAP.b-=lim*2;r.moved=paMapSkip();drawMap(false);PAMAP.vx-=lim*2;r.view=paMapSkip();drawMap(false);"
          "PAMAP.fo=false;r.other=paMapSkip();PAMAP.fo=true;PAMAP.w=-1;r.size=paMapSkip();drawMap(false);PAMAP.fo=false;return r})()")
    ok(k['same'] and not k['moved'] and not k['view'] and not k['other'] and not k['size'],
       'skipped only when following alone moved things under one device pixel', k)
    errs = [x for x in logs if 'AudioContext' not in x and '404' not in x]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
