#!/usr/bin/env python3
# for: task GEM-91
# target: task LLB (19 Dec 2026, v1.734: loop start/end lines run unbroken from the ruler's bottom edge down over the section strip and dark bars above the tracks, like the playhead — not over the grey ruler; in the tracks they stay behind the clips)
"""Task LLB (Loop lines over the section strip and dark bars above the tracks):
   - Run 1 — Standard 1x DPR (viewport 1600x1000, scale=100, xlt=false, pm=3):
     * 1. Unit / spy-context geometry of drawLoopLines():
       - Top-bar call drawLoopLines(g, w, AY, TY+RUL) clips to [X0, TY+RUL, w-X0, AY-(TY+RUL)]
         and draws two 1-px vertical rects at x1 and x2-1 with rgba(255,255,255,.62) when
         loop is ON and rgba(255,255,255,.16) when loop is OFF.
       - Track-area call drawLoopLines(g, w, h) (top omitted) clips to
         [X0, AY, w-X0, min(h, AY+TOTH-V.y)-AY] and draws two 1-px vertical rects down to
         min(h, AY+TOTH-V.y).
       - Early exits (0 fillRect calls) when loopShow() is null, loop is off-screen
         (x2 < X0 or x1 > w), or band height is <= 0 (ye <= y0).
     * 2. drawArr() call order & z-order hook check:
       - drawArr() invokes drawLoopLines twice:
         (a) First with top===undefined (track band), strictly BEFORE drawClipC().
         (b) Second with h===AY and top===TY+RUL (top bars band), strictly AFTER
             drawClipC() and after section strip / tempo / energy arc / chord lane / ruler.
     * 3. Pixel check — minimal top bars (default SECH=0, CLVB dark bar above tracks):
       - Comparing Loop ON vs No Loop at exact loop-start (px1) and loop-end (px2) columns:
         - Grey ruler lower half [TY+LGL.bh()+2, TY+RUL-2]: max RGB diff === 0 (no loop
           lines over the grey ruler).
         - Grey ruler top half [TY+2, TY+LGL.bh()-2]: loop band is painted inside [x1, x2].
         - Dark CLVB bar [TY+RUL, AY-1]: 100% of rows brighter under Loop ON (unbroken),
           and Loop OFF is visibly dimmer than Loop ON while still above No Loop.
     * 4. Pixel check — ALL top strips open (Section strip + Tempo lane + Energy arc +
       Chord lane + CLVB bar):
       - With a coloured section spanning [0, 32] (SECH=19), Tempo lane (44 px), Energy
         arc (40 px), Chord lane (30 px) with a chord spanning [0, 32], and CLVB bar:
         - Grey ruler lower half remains completely untouched (max RGB diff === 0).
         - Every band (section strip, tempo lane, energy arc, chord lane, CLVB bar) has
           100% unbroken white lift across all rows at both px1 and px2 (zero gap from
           TY+RUL down to AY-1).
         - Adjacent control column (px1 - 6) has 0 diff across the top bars.
     * 5. Pixel check — seam continuity at y=AY, z-order behind clips, stop below tracks:
       - Track 0 carries a MIDI clip covering [4, 20] (spanning x1 and x2); Track 1 is
         empty right below it.
       - Empty Track 1 gets full loop-line brightness at px1 and px2; Track 0's clip
         strictly attenuates the loop lines painted behind it (delta_clip < delta_empty * 0.7).
       - Removing Track 0's clip verifies 100% continuous pixels across the y=AY seam
         from TY+RUL straight into the tracks with zero 1-px break.
       - Below the last track (y >= AY + TOTH - V.y + 4): max RGB diff === 0.
     * 6. Pixel check — left-edge clipping & LPV live drag preview:
       - Scrolling V.x=10 so x1 < X0 clips left of X0 (zero leak in [0, X0-2]) while x2
         continues unbroken over [TY+RUL, AY-1].
       - Setting LPV={a:10, b:18, on:true} moves the active top-bar lines immediately to
         beats 10 and 18 while clearing beats 8 and 16.
     * Zero console/page errors.
   - Run 2 — High-DPI 2x Retina (viewport 1280x800, device_scale_factor=2, scale=100):
     * Loop lines render as crisp 1-device-pixel vertical hairlines at exact
       px1 = round(x1 * 2) and px2 = round((x2 - 0.5) * 2) over [TY+RUL, AY),
       with 0 diff on immediate neighbor device columns (px1 - 1, px1 + 1) and 0 diff
       in the grey ruler lower half.
     * Zero console/page errors.
   python3 tools/ui-tests/taskLLB.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'function drawLoopLines(' not in SRC
    or 'drawLoopLines(g,w,AY,TY+RUL)' not in SRC
    or 'task LLB' not in SRC
):
    print('task LLB is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAMES = (
    "()=>new Promise(res=>{setTimeout(()=>{let n=4;"
    "const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)},30)})"
)
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def make_ui_init(flag_key, extra_ui=None):
    ui = {
        "order": ["arr", "fx", "tr", "map"],
        "splash": False,
        "lat3": 1,
        "glassChecked": 1,
        "wsShow": False,
        "p1pAuto": False,
        "scale": 100,
        "scaleAuto": False,
        "fxHide": False,
        "xlt": False,
        "pm": 3,
        "clvV": "arr",
        "tracksRight": False,
    }
    if extra_ui:
        ui.update(extra_ui)
    return (
        "(()=>{"
        f"if(!sessionStorage.getItem({json.dumps(flag_key)})){{"
        f"sessionStorage.setItem({json.dumps(flag_key)},'1');"
        f"localStorage.setItem('audiolab-ui',{json.dumps(json.dumps(ui))});"
        "}"
        "})();"
    )


def attach_routes(pg, root):
    def app(r):
        u = r.request.url.split('?')[0].replace('https://app.test/', '')
        if u == 'index.html':
            return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
        f = os.path.join(root, u)
        if os.path.isfile(f):
            ct = 'image/png' if f.endswith('.png') else 'application/octet-stream'
            return r.fulfill(status=200, content_type=ct, body=open(f, 'rb').read())
        return r.fulfill(status=404, body=b'')

    pg.route('https://app.test/**', alsong(app))


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function(
        "()=>{try{return AudioLab.run("
        "'typeof drawLoopLines===\"function\"&&typeof drawArr===\"function\"&&typeof loopX===\"function\"&&typeof lgfSecSet===\"function\"'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def open_ctx(b, root, init_scripts, width=1600, height=1000, dpr=1):
    ctx = b.new_context(viewport={'width': width, 'height': height}, device_scale_factor=dpr)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and 'Failed to load resource' not in m.text
        ):
            logs.append('console: ' + m.text)

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)))
    for sc in init_scripts:
        pg.add_init_script(sc)
    attach_routes(pg, root)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    wait_ready(pg)

    def R(code):
        return pg.evaluate("(c)=>AudioLab.run(c)", code)

    return ctx, pg, R, logs


SETUP_SCENE_JS = """(()=>{
  if(typeof stop==='function')stop();
  if(typeof devHide==='function')devHide(true);
  if(typeof clvSetView==='function'&&clvOn())clvSetView('arr');
  UI.tracksRight=false;
  UI.clipA=100;
  UI.lglGrid=true;
  UI.tempoLane=false;
  UI.niArc=false;
  if(typeof clnShow==='function')clnShow(false);
  lgfSecSet(false);
  S.sections=[];
  delete S.chords;
  const t0=mkTrack('inst','saw','LLB Clipped','#224488');
  t0.clips.push({
    id:rid(),name:'Long Clip',start:4,len:16,off:0,mute:false,
    notes:[{p:48,s:1,l:1,v:.8},{p:52,s:14,l:1,v:.8}]
  });
  const t1=mkTrack('inst','saw','LLB Empty','#3ecf8e');
  S.tracks=[t0,t1];
  selT=t0.id;selC=null;SELCS.clear();hovC=null;
  pos=0;initFit=true;V.x=0;V.y=0;V.ppb=32;V.th=68;
  S.loopRange={a:8,b:16};S.loop=true;LPV=null;
  if(typeof UVT==='object')UVT.force=1;
  renderHeaders();
  drawArr();
  return{
    X0,TY,RUL,SECH,AY,TOTH,CLVB:window.CLVB||0,
    w:arr.width,h:arr.height,dpr:window.devicePixelRatio||1,zoom:ZOOM,
    bh:LGL.bh(),th0:lgzTh(0),th1:lgzTh(1),
    x1:loopX().x1,x2:loopX().x2
  };
})()"""

CAPTURE_HELPER_JS = """(()=>{
  window.__llbSnap=function(cols,yMin,yMax){
    if(typeof UVT==='object')UVT.force=1;
    drawArr();
    const g=arr.getContext('2d');
    const W=arr.width,H=arr.height;
    const y0=Math.max(0,Math.floor(yMin)),y1=Math.min(H-1,Math.floor(yMax));
    const out={};
    for(const cx of cols){
      const px=Math.max(0,Math.min(W-1,Math.round(cx)));
      const d=g.getImageData(px,y0,1,Math.max(1,y1-y0+1)).data;
      const arrY=[];
      for(let i=0;i<d.length;i+=4)arrY.push([d[i],d[i+1],d[i+2]]);
      out[px]=arrY;
    }
    return{y0,y1,cols:out,TY,RUL,SECH,AY,TOTH,CLVB:window.CLVB||0,bh:LGL.bh(),dpr:window.devicePixelRatio||1};
  };
  window.__llbDiffStats=function(aCol,bCol,y0,rStart,rEnd){
    let minD=1e9,maxD=-1e9,maxAbs=0,posN=0,tot=0;
    const ds=[];
    for(let y=rStart;y<=rEnd;y++){
      const idx=y-y0;
      if(idx<0||idx>=aCol.length||idx>=bCol.length)continue;
      const a=aCol[idx],b=bCol[idx];
      const dr=a[0]-b[0],dg=a[1]-b[1],db=a[2]-b[2];
      const mean=(dr+dg+db)/3;
      const absM=Math.max(Math.abs(dr),Math.abs(dg),Math.abs(db));
      ds.push(mean);
      if(mean<minD)minD=mean;
      if(mean>maxD)maxD=mean;
      if(absM>maxAbs)maxAbs=absM;
      if(mean>0)posN++;
      tot++;
    }
    ds.sort((u,v)=>u-v);
    const med=ds.length?ds[ds.length>>1]:0;
    return{tot,posN,minD:tot?+minD.toFixed(1):0,med:+med.toFixed(1),maxD:tot?+maxD.toFixed(1):0,maxAbs};
  };
  return true;
})()"""


def run_standard_1x(b, root):
    print('\n=== Run 1: Standard 1x DPR (task LLB full suite) ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('llb_r1')], width=1600, height=1000, dpr=1)
    try:
        sc = J(R, SETUP_SCENE_JS)
        R(CAPTURE_HELPER_JS)
        pg.evaluate(WAIT_FRAMES)
        ok(
            sc['dpr'] == 1 and sc['zoom'] == 1 and sc['X0'] == 216
            and sc['x1'] == 472 and sc['x2'] == 728 and sc['AY'] > sc['TY'] + sc['RUL'],
            'Run 1 setup: 1x DPR, loop at x1=472..x2=728, AY strictly below TY+RUL',
            sc,
        )

        # ---- 1. Unit / spy-context geometry of drawLoopLines() ----
        spy = J(
            R,
            "(()=>{"
            "const mkSpy=()=>{"
            "  const clips=[],rects=[],fills=[];"
            "  const g={fillStyle:'',save(){},restore(){},beginPath(){},"
            "    rect(x,y,w,h){clips.push([x,y,w,h])},clip(){},"
            "    fillRect(x,y,w,h){rects.push([x,y,w,h]);fills.push(this.fillStyle)}};"
            "  return{g,clips,rects,fills};"
            "};"
            "const w=arr.width/DPX,h=arr.height/DPX;"
            "S.loopRange={a:8,b:16};S.loop=true;LPV=null;"
            "const sTopOn=mkSpy();drawLoopLines(sTopOn.g,w,AY,TY+RUL);"
            "const sTrkOn=mkSpy();drawLoopLines(sTrkOn.g,w,h);"
            "S.loop=false;"
            "const sTopOff=mkSpy();drawLoopLines(sTopOff.g,w,AY,TY+RUL);"
            "const sTrkOff=mkSpy();drawLoopLines(sTrkOff.g,w,h);"
            "S.loopRange=null;S.loop=false;"
            "const sNone=mkSpy();drawLoopLines(sNone.g,w,AY,TY+RUL);"
            "S.loopRange={a:8,b:16};S.loop=true;"
            "const sZero=mkSpy();drawLoopLines(sZero.g,w,TY+RUL,TY+RUL);"
            "const oldVx=V.x;V.x=40;"
            "const sLeft=mkSpy();drawLoopLines(sLeft.g,w,AY,TY+RUL);"
            "V.x=-200;"
            "const sRight=mkSpy();drawLoopLines(sRight.g,w,AY,TY+RUL);"
            "V.x=oldVx;"
            "return{"
            "  X0,w,h,TY,RUL,AY,TOTH,vy:V.y,"
            "  topOn:{clips:sTopOn.clips,rects:sTopOn.rects,fills:sTopOn.fills},"
            "  trkOn:{clips:sTrkOn.clips,rects:sTrkOn.rects,fills:sTrkOn.fills},"
            "  topOff:{fills:sTopOff.fills,rects:sTopOff.rects},"
            "  trkOff:{fills:sTrkOff.fills,rects:sTrkOff.rects},"
            "  noneN:sNone.rects.length,zeroN:sZero.rects.length,"
            "  leftN:sLeft.rects.length,rightN:sRight.rects.length"
            "};"
            "})()",
        )
        top_y0 = spy['TY'] + spy['RUL']
        top_h = spy['AY'] - top_y0
        trk_h = min(spy['h'], spy['AY'] + spy['TOTH'] - spy['vy']) - spy['AY']
        ok(
            spy['topOn']['clips'] == [[spy['X0'], top_y0, spy['w'] - spy['X0'], top_h]]
            and spy['topOn']['rects'] == [[472, top_y0, 1, top_h], [727, top_y0, 1, top_h]]
            and spy['topOn']['fills'] == ['rgba(255,255,255,.62)', 'rgba(255,255,255,.62)'],
            'spy: top-bar drawLoopLines(g,w,AY,TY+RUL) clips and draws [TY+RUL, AY] at x1 and x2-1',
            spy['topOn'],
        )
        ok(
            spy['trkOn']['clips'] == [[spy['X0'], spy['AY'], spy['w'] - spy['X0'], trk_h]]
            and spy['trkOn']['rects'] == [[472, spy['AY'], 1, trk_h], [727, spy['AY'], 1, trk_h]]
            and spy['trkOn']['fills'] == ['rgba(255,255,255,.62)', 'rgba(255,255,255,.62)'],
            'spy: track-area drawLoopLines(g,w,h) clips and draws [AY, AY+TOTH-V.y]',
            spy['trkOn'],
        )
        ok(
            spy['topOff']['fills'] == ['rgba(255,255,255,.16)', 'rgba(255,255,255,.16)']
            and spy['trkOff']['fills'] == ['rgba(255,255,255,.16)', 'rgba(255,255,255,.16)']
            and len(spy['topOff']['rects']) == 2
            and len(spy['trkOff']['rects']) == 2,
            'spy: loop OFF uses muted rgba(255,255,255,.16) for both top-bar and track calls',
            {'topOff': spy['topOff']['fills'], 'trkOff': spy['trkOff']['fills']},
        )
        ok(
            spy['noneN'] == 0 and spy['zeroN'] == 0 and spy['leftN'] == 0 and spy['rightN'] == 0,
            'spy: early-exits with 0 draws for no-loop, zero-height band, and off-screen loops',
            {k: spy[k] for k in ('noneN', 'zeroN', 'leftN', 'rightN')},
        )

        # ---- 2. drawArr() exact call order & z-order hook check ----
        order = J(
            R,
            "(()=>{"
            "const ev=[];"
            "const origLL=drawLoopLines,origCC=drawClipC,origRul=dsA1Ruler;"
            "drawLoopLines=function(g,w,h,top){ev.push({k:'ll',h,top:top===undefined?null:top});return origLL.apply(this,arguments)};"
            "drawClipC=function(){ev.push({k:'clip'});return origCC.apply(this,arguments)};"
            "dsA1Ruler=function(){ev.push({k:'ruler'});return origRul.apply(this,arguments)};"
            "try{if(typeof UVT==='object')UVT.force=1;drawArr();}finally{drawLoopLines=origLL;drawClipC=origCC;dsA1Ruler=origRul;}"
            "return{ev,AY,topEdge:TY+RUL};"
            "})()",
        )
        ev = order['ev']
        ll_idx = [i for i, e in enumerate(ev) if e['k'] == 'll']
        clip_idx = [i for i, e in enumerate(ev) if e['k'] == 'clip']
        rul_idx = [i for i, e in enumerate(ev) if e['k'] == 'ruler']
        ok(
            len(ll_idx) == 2 and len(clip_idx) >= 1 and len(rul_idx) == 1
            and ev[ll_idx[0]]['top'] is None
            and ll_idx[0] < clip_idx[0]
            and ev[ll_idx[1]]['top'] == order['topEdge']
            and ev[ll_idx[1]]['h'] == order['AY']
            and ll_idx[1] > clip_idx[-1]
            and ll_idx[1] > rul_idx[0],
            'drawArr call order: track drawLoopLines runs before clips; top-bar drawLoopLines(g,w,AY,TY+RUL) runs after clips and ruler',
            {'ll_idx': ll_idx, 'clip_idx': clip_idx, 'rul_idx': rul_idx, 'ev': ev},
        )

        # ---- 3. Pixel verification: minimal top bars (SECH=0, CLVB dark bar only) ----
        min_res = J(
            R,
            "(()=>{"
            "lgfSecSet(false);UI.tempoLane=false;UI.niArc=false;if(typeof clnShow==='function')clnShow(false);"
            "S.sections=[];delete S.chords;"
            "const cols=[466,472,600,727];"
            "const yMin=TY,yMax=AY+TOTH+40;"
            "S.loopRange=null;S.loop=false;LPV=null;"
            "const sNo=__llbSnap(cols,yMin,yMax);"
            "S.loopRange={a:8,b:16};S.loop=true;"
            "const sOn=__llbSnap(cols,yMin,yMax);"
            "S.loop=false;"
            "const sOff=__llbSnap(cols,yMin,yMax);"
            "S.loop=true;"
            "const rLo0=sOn.TY+sOn.bh+2,rLo1=sOn.TY+sOn.RUL-2;"
            "const rHi0=sOn.TY+2,rHi1=sOn.TY+sOn.bh-2;"
            "const bar0=sOn.TY+sOn.RUL,bar1=sOn.AY-1;"
            "return{"
            "  TY:sOn.TY,RUL:sOn.RUL,SECH:sOn.SECH,AY:sOn.AY,CLVB:sOn.CLVB,bandH:sOn.AY-(sOn.TY+sOn.RUL),"
            "  rulerLoStart:__llbDiffStats(sOn.cols[472],sNo.cols[472],sOn.y0,rLo0,rLo1),"
            "  rulerLoEnd:__llbDiffStats(sOn.cols[727],sNo.cols[727],sOn.y0,rLo0,rLo1),"
            "  rulerHiMid:__llbDiffStats(sOn.cols[600],sNo.cols[600],sOn.y0,rHi0,rHi1),"
            "  barOnStart:__llbDiffStats(sOn.cols[472],sNo.cols[472],sOn.y0,bar0,bar1),"
            "  barOnEnd:__llbDiffStats(sOn.cols[727],sNo.cols[727],sOn.y0,bar0,bar1),"
            "  barOffStart:__llbDiffStats(sOff.cols[472],sNo.cols[472],sOn.y0,bar0,bar1),"
            "  barOffEnd:__llbDiffStats(sOff.cols[727],sNo.cols[727],sOn.y0,bar0,bar1),"
            "  ctrlBar:__llbDiffStats(sOn.cols[466],sNo.cols[466],sOn.y0,bar0,bar1)"
            "};"
            "})()",
        )
        ok(
            min_res['SECH'] == 0 and min_res['bandH'] >= 20,
            'Minimal layout: section strip hidden (SECH=0) while CLVB dark bar sits above tracks',
            {k: min_res[k] for k in ('TY', 'RUL', 'SECH', 'AY', 'CLVB', 'bandH')},
        )
        ok(
            min_res['rulerLoStart']['maxAbs'] == 0 and min_res['rulerLoEnd']['maxAbs'] == 0,
            'Minimal layout: lower half of grey ruler has 0 pixel diff at x1 and x2 (no loop lines over ruler)',
            {'start': min_res['rulerLoStart'], 'end': min_res['rulerLoEnd']},
        )
        ok(
            min_res['rulerHiMid']['maxAbs'] > 40,
            'Minimal layout: top half of ruler still paints the loop band between x1 and x2',
            min_res['rulerHiMid'],
        )
        ok(
            min_res['barOnStart']['posN'] == min_res['barOnStart']['tot']
            and min_res['barOnEnd']['posN'] == min_res['barOnEnd']['tot']
            and min_res['barOnStart']['minD'] >= 80
            and min_res['barOnEnd']['minD'] >= 80
            and min_res['ctrlBar']['maxAbs'] == 0,
            'Minimal layout: loop ON draws unbroken bright lines across the dark bar above tracks (0 diff on control col)',
            {'start': min_res['barOnStart'], 'end': min_res['barOnEnd'], 'ctrl': min_res['ctrlBar']},
        )
        ok(
            min_res['barOffStart']['posN'] == min_res['barOffStart']['tot']
            and min_res['barOffEnd']['posN'] == min_res['barOffEnd']['tot']
            and 15 <= min_res['barOffStart']['med'] < min_res['barOnStart']['med'] * 0.5
            and 15 <= min_res['barOffEnd']['med'] < min_res['barOnEnd']['med'] * 0.5,
            'Minimal layout: loop OFF draws visibly dimmer unbroken lines across the dark bar above tracks',
            {'offStart': min_res['barOffStart'], 'offEnd': min_res['barOffEnd'], 'onMed': min_res['barOnStart']['med']},
        )

        # ---- 4. Pixel verification: ALL top strips open (Section + Tempo + Energy Arc + Chord + CLVB) ----
        full_res = J(
            R,
            "(()=>{"
            "lgfSecSet(true);"
            "S.sections=[{id:rid(),start:0,len:32,name:'Drop',color:'#4cc9f0'}];"
            "UI.tempoLane=true;"
            "UI.niArc=true;"
            "if(typeof NI==='object'&&NI.arc&&NI.arc.et){clearTimeout(NI.arc.et);NI.arc.et=0}"
            "if(typeof clnShow==='function')clnShow(true);"
            "S.chords=[{b:0,l:32,r:9,q:'min'}];"
            "const cols=[466,472,727];"
            "/* measure updated AY first */"
            "S.loopRange=null;S.loop=false;LPV=null;"
            "if(typeof UVT==='object')UVT.force=1;drawArr();"
            "const yMin=TY,yMax=AY+TOTH+40;"
            "const sNo=__llbSnap(cols,yMin,yMax);"
            "S.loopRange={a:8,b:16};S.loop=true;"
            "const sOn=__llbSnap(cols,yMin,yMax);"
            "if(typeof NI==='object'&&NI.arc&&NI.arc.et){clearTimeout(NI.arc.et);NI.arc.et=0}"
            "const yTop=sOn.TY+sOn.RUL;"
            "const ySec0=yTop,ySec1=ySec0+sOn.SECH-1;"
            "const yTmp0=ySec1+1,yTmp1=yTmp0+44-1;"
            "const yArc0=yTmp1+1,yArc1=yArc0+NI_ARC_H-1;"
            "const yChd0=yArc1+1,yChd1=yChd0+CLN.H-1;"
            "const yClv0=yChd1+1,yClv1=sOn.AY-1;"
            "const rLo0=sOn.TY+sOn.bh+2,rLo1=sOn.TY+sOn.RUL-2;"
            "const st=(col,a,b)=>__llbDiffStats(sOn.cols[col],sNo.cols[col],sOn.y0,a,b);"
            "return{"
            "  TY:sOn.TY,RUL:sOn.RUL,SECH:sOn.SECH,AY:sOn.AY,bandH:sOn.AY-yTop,"
            "  bands:{sec:[ySec0,ySec1],tmp:[yTmp0,yTmp1],arc:[yArc0,yArc1],chd:[yChd0,yChd1],clv:[yClv0,yClv1]},"
            "  rulerLo:[st(472,rLo0,rLo1),st(727,rLo0,rLo1)],"
            "  sec:[st(472,ySec0,ySec1),st(727,ySec0,ySec1)],"
            "  tmp:[st(472,yTmp0,yTmp1),st(727,yTmp0,yTmp1)],"
            "  arc:[st(472,yArc0,yArc1),st(727,yArc0,yArc1)],"
            "  chd:[st(472,yChd0,yChd1),st(727,yChd0,yChd1)],"
            "  clv:[st(472,yClv0,yClv1),st(727,yClv0,yClv1)],"
            "  allTop:[st(472,yTop,sOn.AY-1),st(727,yTop,sOn.AY-1)],"
            "  ctrlTop:st(466,yTop,sOn.AY-1),"
            "  /* track 0 (clipped), track 1 (empty), below last track */"
            "  trk0Clip:[st(472,sOn.AY+TRY[0]+Math.round(lgzTh(0)*0.35),sOn.AY+TRY[0]+Math.round(lgzTh(0)*0.78)),st(727,sOn.AY+TRY[0]+Math.round(lgzTh(0)*0.35),sOn.AY+TRY[0]+Math.round(lgzTh(0)*0.78))],"
            "  trk1Empty:[st(472,sOn.AY+TRY[1]+10,sOn.AY+TRY[1]+lgzTh(1)-10),st(727,sOn.AY+TRY[1]+10,sOn.AY+TRY[1]+lgzTh(1)-10)],"
            "  belowTracks:[st(472,sOn.AY+sOn.TOTH+4,Math.min(arr.height-2,sOn.AY+sOn.TOTH+32)),st(727,sOn.AY+sOn.TOTH+4,Math.min(arr.height-2,sOn.AY+sOn.TOTH+32))]"
            "};"
            "})()",
        )
        ok(
            full_res['SECH'] == 19 and full_res['bandH'] >= 133,
            'All top strips open: SECH=19 + Tempo(44) + Arc(40) + Chord(30) + CLVB(22) above tracks',
            {'SECH': full_res['SECH'], 'AY': full_res['AY'], 'bandH': full_res['bandH'], 'bands': full_res['bands']},
        )
        ok(
            all(x['maxAbs'] == 0 for x in full_res['rulerLo']),
            'All top strips open: grey ruler lower half still has 0 pixel diff at x1 and x2',
            full_res['rulerLo'],
        )
        for key, label, min_med in [
            ('sec', 'Section strip (over coloured Drop section)', 50),
            ('tmp', 'Tempo lane', 80),
            ('arc', 'Energy arc lane', 80),
            ('chd', 'Chord lane (over coloured Am chord block)', 50),
            ('clv', 'CLVB dark bar above first track', 80),
        ]:
            s0, s1 = full_res[key]
            ok(
                s0['tot'] > 0 and s1['tot'] > 0
                and s0['posN'] == s0['tot'] and s1['posN'] == s1['tot']
                and s0['minD'] >= 8 and s1['minD'] >= 8
                and s0['med'] >= min_med and s1['med'] >= min_med,
                f'{label}: 100% of rows show unbroken white loop lines at both x1 and x2',
                {'start': s0, 'end': s1},
            )
        ok(
            full_res['allTop'][0]['posN'] == full_res['allTop'][0]['tot']
            and full_res['allTop'][1]['posN'] == full_res['allTop'][1]['tot']
            and full_res['allTop'][0]['tot'] == full_res['bandH']
            and full_res['ctrlTop']['maxAbs'] == 0,
            'Unbroken continuity: every single pixel row from TY+RUL to AY-1 is lit at x1 and x2 with 0 diff on control col',
            {'start': full_res['allTop'][0], 'end': full_res['allTop'][1], 'ctrl': full_res['ctrlTop']},
        )

        # ---- 5. Tracks z-order (behind clips) + empty track + seam at y=AY + stop below last track ----
        ok(
            full_res['trk1Empty'][0]['posN'] == full_res['trk1Empty'][0]['tot']
            and full_res['trk1Empty'][1]['posN'] == full_res['trk1Empty'][1]['tot']
            and full_res['trk1Empty'][0]['med'] >= 80
            and full_res['trk1Empty'][1]['med'] >= 80,
            'Empty track below: loop lines draw full brightness at x1 and x2',
            full_res['trk1Empty'],
        )
        ok(
            full_res['trk0Clip'][0]['med'] < full_res['trk1Empty'][0]['med'] * 0.7
            and full_res['trk0Clip'][1]['med'] < full_res['trk1Empty'][1]['med'] * 0.7,
            'Clipped track: loop lines stay behind the clip (strictly attenuated vs empty track)',
            {'clip': full_res['trk0Clip'], 'empty': full_res['trk1Empty']},
        )
        ok(
            all(x['maxAbs'] == 0 for x in full_res['belowTracks']),
            'Below last track: loop lines stop cleanly at AY + TOTH - V.y (0 diff below)',
            full_res['belowTracks'],
        )

        # Remove Track 0 clip to verify zero-gap seam across y = AY into empty Track 0
        seam = J(
            R,
            "(()=>{"
            "const savedClips=S.tracks[0].clips.slice();"
            "S.tracks[0].clips=[];"
            "const cols=[472,727];"
            "const yMin=AY-16,yMax=AY+24;"
            "S.loopRange=null;S.loop=false;LPV=null;"
            "const sNo=__llbSnap(cols,yMin,yMax);"
            "S.loopRange={a:8,b:16};S.loop=true;"
            "const sOn=__llbSnap(cols,yMin,yMax);"
            "S.tracks[0].clips=savedClips;"
            "const a=sOn.AY-12,b=sOn.AY+20;"
            "return{"
            "  AY:sOn.AY,"
            "  start:__llbDiffStats(sOn.cols[472],sNo.cols[472],sOn.y0,a,b),"
            "  end:__llbDiffStats(sOn.cols[727],sNo.cols[727],sOn.y0,a,b)"
            "};"
            "})()",
        )
        ok(
            seam['start']['posN'] == seam['start']['tot']
            and seam['end']['posN'] == seam['end']['tot']
            and seam['start']['minD'] >= 80
            and seam['end']['minD'] >= 80,
            'Seam continuity across y=AY: zero gap between top-bar loop lines and track-area loop lines',
            seam,
        )

        # ---- 6. Left-edge clipping (x1 < X0) & LPV live drag preview ----
        clip_lpv = J(
            R,
            "(()=>{"
            "UI.niArc=false;if(typeof NI==='object'&&NI.arc&&NI.arc.et){clearTimeout(NI.arc.et);NI.arc.et=0}"
            "/* Left-edge clip: scroll V.x=10 so a=8 is left of X0 (216-64=152) and b=16 is at 216+192=408 */"
            "V.x=10;"
            "S.loopRange=null;S.loop=false;LPV=null;"
            "if(typeof UVT==='object')UVT.force=1;drawArr();"
            "const yTop=TY+RUL,yEnd=AY-1;"
            "const xOut=152,xIn=407;"
            "const sNo=__llbSnap([xOut,xIn],yTop,yEnd);"
            "S.loopRange={a:8,b:16};S.loop=true;"
            "const sOn=__llbSnap([xOut,xIn],yTop,yEnd);"
            "const leftClip=__llbDiffStats(sOn.cols[xOut],sNo.cols[xOut],sOn.y0,yTop,yEnd);"
            "const rightVis=__llbDiffStats(sOn.cols[xIn],sNo.cols[xIn],sOn.y0,yTop,yEnd);"
            "/* LPV live preview: restore V.x=0, S.loopRange={a:8,b:16} off, LPV={a:10,b:18,on:true} -> x1=536, x2=792 (791) */"
            "V.x=0;S.loopRange=null;S.loop=false;LPV=null;"
            "const sNo2=__llbSnap([472,536,727,791],yTop,yEnd);"
            "S.loopRange={a:8,b:16};S.loop=false;LPV={a:10,b:18,on:true};"
            "const sLpv=__llbSnap([472,536,727,791],yTop,yEnd);"
            "LPV=null;S.loop=true;"
            "return{"
            "  leftClip,rightVis,"
            "  oldStart:__llbDiffStats(sLpv.cols[472],sNo2.cols[472],sLpv.y0,yTop,yEnd),"
            "  oldEnd:__llbDiffStats(sLpv.cols[727],sNo2.cols[727],sLpv.y0,yTop,yEnd),"
            "  lpvStart:__llbDiffStats(sLpv.cols[536],sNo2.cols[536],sLpv.y0,yTop,yEnd),"
            "  lpvEnd:__llbDiffStats(sLpv.cols[791],sNo2.cols[791],sLpv.y0,yTop,yEnd)"
            "};"
            "})()",
        )
        ok(
            clip_lpv['leftClip']['maxAbs'] == 0
            and clip_lpv['rightVis']['posN'] == clip_lpv['rightVis']['tot']
            and clip_lpv['rightVis']['med'] >= 60,
            'Left-edge clipping: scrolled x1 < X0 does not leak under headers while x2 stays unbroken',
            {'leftClip': clip_lpv['leftClip'], 'rightVis': clip_lpv['rightVis']},
        )
        ok(
            clip_lpv['oldStart']['maxAbs'] == 0
            and clip_lpv['oldEnd']['maxAbs'] == 0
            and clip_lpv['lpvStart']['posN'] == clip_lpv['lpvStart']['tot']
            and clip_lpv['lpvEnd']['posN'] == clip_lpv['lpvEnd']['tot']
            and clip_lpv['lpvStart']['med'] >= 60
            and clip_lpv['lpvEnd']['med'] >= 60,
            'LPV preview: dragging loop range immediately moves active top-bar lines to LPV bounds',
            {k: clip_lpv[k] for k in ('oldStart', 'oldEnd', 'lpvStart', 'lpvEnd')},
        )

        # Clean up timers/UI before closing
        R("(()=>{UI.niArc=false;UI.tempoLane=false;if(typeof clnShow==='function')clnShow(false);lgfSecSet(false);if(typeof NI==='object'&&NI.arc&&NI.arc.et){clearTimeout(NI.arc.et);NI.arc.et=0}})()")
        pg.evaluate(WAIT_FRAMES)
        ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
    finally:
        ctx.close()


def run_retina_2x(b, root):
    print('\n=== Run 2: High-DPI 2x Retina (crisp 1-device-px hairline check) ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('llb_r2')], width=1280, height=800, dpr=2)
    try:
        sc = J(R, SETUP_SCENE_JS)
        R(CAPTURE_HELPER_JS)
        pg.evaluate(WAIT_FRAMES)
        r2 = J(
            R,
            "(()=>{"
            "lgfSecSet(true);"
            "S.sections=[{id:rid(),start:0,len:32,name:'Drop',color:'#4cc9f0'}];"
            "UI.tempoLane=true;"
            "const d=window.devicePixelRatio||1;"
            "S.loopRange=null;S.loop=false;LPV=null;"
            "if(typeof UVT==='object')UVT.force=1;drawArr();"
            "/* x1=472 -> dev px 944; x2=728 -> x2-1/2=727.5 -> dev px 1455 */"
            "const px1=Math.round(472*d),px2=Math.round((728-1/d)*d);"
            "const cols=[px1-1,px1,px1+1,px2-1,px2,px2+1];"
            "const yMin=Math.floor(TY*d),yMax=Math.floor((AY+40)*d);"
            "const sNo=__llbSnap(cols,yMin,yMax);"
            "S.loopRange={a:8,b:16};S.loop=true;"
            "const sOn=__llbSnap(cols,yMin,yMax);"
            "const top0=Math.round((sOn.TY+sOn.RUL)*d),top1=Math.round(sOn.AY*d)-1;"
            "const rLo0=Math.round((sOn.TY+sOn.bh+2)*d),rLo1=Math.round((sOn.TY+sOn.RUL-2)*d);"
            "const st=(c,a,b)=>__llbDiffStats(sOn.cols[c],sNo.cols[c],sOn.y0,a,b);"
            "return{"
            "  d,zoom:ZOOM,px1,px2,topRows:top1-top0+1,"
            "  on1:st(px1,top0,top1),l1:st(px1-1,top0,top1),r1:st(px1+1,top0,top1),"
            "  on2:st(px2,top0,top1),l2:st(px2-1,top0,top1),r2:st(px2+1,top0,top1),"
            "  rul1:st(px1,rLo0,rLo1),rul2:st(px2,rLo0,rLo1)"
            "};"
            "})()",
        )
        ok(
            r2['d'] == 2 and r2['zoom'] == 1 and r2['topRows'] >= 120,
            'Run 2 setup: 2x DPR active with section strip + tempo lane + CLVB bar',
            {'d': r2['d'], 'zoom': r2['zoom'], 'px1': r2['px1'], 'px2': r2['px2'], 'topRows': r2['topRows']},
        )
        ok(
            r2['on1']['posN'] == r2['on1']['tot']
            and r2['on2']['posN'] == r2['on2']['tot']
            and r2['on1']['minD'] >= 8
            and r2['on2']['minD'] >= 8
            and r2['on1']['med'] >= 80
            and r2['on2']['med'] >= 80,
            'Run 2 (2x DPR): unbroken white loop lines over every device-pixel row from TY+RUL to AY',
            {'on1': r2['on1'], 'on2': r2['on2']},
        )
        ok(
            r2['l1']['maxAbs'] == 0 and r2['r1']['maxAbs'] == 0
            and r2['l2']['maxAbs'] == 0 and r2['r2']['maxAbs'] == 0,
            'Run 2 (2x DPR): exact 1-device-pixel hairline width (0 diff on immediate +-1 px neighbors)',
            {'l1': r2['l1'], 'r1': r2['r1'], 'l2': r2['l2'], 'r2': r2['r2']},
        )
        ok(
            r2['rul1']['maxAbs'] == 0 and r2['rul2']['maxAbs'] == 0,
            'Run 2 (2x DPR): lower half of grey ruler has 0 diff at px1 and px2',
            {'rul1': r2['rul1'], 'rul2': r2['rul2']},
        )
        ok(len(logs) == 0, 'Run 2: zero console/page errors', logs)
    finally:
        ctx.close()


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            run_standard_1x(b, root)
            run_retina_2x(b, root)
        finally:
            b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f", {len(FAIL)} FAILED" if FAIL else ""))
    if FAIL:
        for f in FAIL:
            print('  FAIL:', f)
        sys.exit(1)


if __name__ == '__main__':
    main()
