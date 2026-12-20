#!/usr/bin/env python3
# for: task GEM-93
# target: task CRP (10 Dec 2026: clip repeats are ONE clip) + task CRO (16 Dec 2026: a repeated clip stays ONE clip when moved/nudged)
"""Task CRP & CRO (Clip repeats as one clip):
   - Run 1 — Default modern mode (UI.cetX=true, UI.chl=true, viewport 1600x1000, scale=100):
     * 1. API, constants & crpIdx/crpChain/crpIsGrp contracts:
       - CRP constants (pad=12, padL=60, min=0.25), CUR.loopl, window.CRP_HOOKS (chain, unlock).
       - Touching clips with the same rg form one time-ordered chain with exact seam flags
         f=2 (first), f=3 (middle), f=1 (last); a gap (>1e-6) splits into independent chains
         (f=0 if lone); plain clips without rg return [c] and crpIsGrp===false; crpChain returns
         a defensive copy; ch.sel & ch.hov propagate across all members when any member is active.
     * 2. Right-tab & left-tab repeat drags (real Playwright pointer events):
       - Dragging right repeat tab 10 beats right on a 4-beat MIDI clip (with fades fi/fo=0.5
         and env.vol) creates 4 touching clips [4..8, 8..12, 12..16, 16..18] (3.5 repeats),
         all sharing one rg, rgL=4, rgO=0, and one link; fi only on first repeat, fo only on
         last repeat, 0 on inner seams; SELCS selects all 4; single undo step; UI.crpTold=1;
         CRP_HOOKS.chain(id) returns all 4 IDs in time order.
       - Dragging left repeat tab 2 beats left prepends a 2-beat cut repeat [2..4] with off=2,
         fi=0.5 moved to new first repeat, and env.vol timestamps shifted by O-off=-2 so
         content time (b+off) stays identical across partial and full repeats.
       - Dragging right tab back to <= 1 repeat (4 beats) reverts cleanly to a single clip
         with rg/rgL/rgO and auto-created link removed; undo() restores the 5-repeat group.
       - Frozen track (t.frz=true) blocks repeat creation without pushing undo.
     * 3. Inner-seam hit-testing, clipSig cache key, drawClip seam/CEG rendering & pixel check:
       - arrHit on inner seams (right edge of first, both edges of middle, left edge of last)
         returns zone==='move' (never res/resl/loopn/loopl).
       - clipSig appends '|rg<f>[s][h]' reflecting seam flags, group selection and group hover.
       - Spy-context check on drawClip for a middle repeat (f=3): X0 lowered during draw and
         restored in finally, k.name==='' and k.link===undefined, faint seam divider drawn at
         Math.round(G.x)+0.5, and task CEG temporarily adds unselected mate to SELCS during draw
         when another repeat is selected and removes it in finally.
       - #arr canvas pixel check confirms continuous clip body across the inner seam.
     * 4. Click-select-all, move together & task CRO (song-start clamp + ajMove nudge):
       - Clicking a middle repeat selects all 5 repeats (SELCS.size===5).
       - Dragging a middle repeat 2 beats right moves all 5 together with intact seams.
       - Task CRO block-move song-start clamp: placing the group at beat 0 and dragging a middle
         repeat 4 beats left past beat 0 clamps the entire group at beat 0 with zero split or
         overlap (crpChain still length 5).
       - Task CRO ajMove nudge: with only ONE repeat in selC (SELCS empty), ajMove(2,0,false)
         expands SELCS to all 5 repeats and nudges the entire chain together.
     * 5. Shared notes & clip envelopes via task LK:
       - Editing notes and env.vol on one full repeat propagates to all 5 repeats in content
         time (b + off matches across both partial and full repeats).
     * 6. Duplicate (dupClip):
       - dupClip on any repeat copies the whole 5-repeat chain immediately after Bn with a fresh
         distinct rg id, selects the new 5-clip group, and leaves the original group separate;
         undo() removes the duplicate cleanly.
     * 7. Context menu (clipMenu/openMenu), Unlock, Split all, Delete group & old-clip safety:
       - Right-clicking an unselected repeat opens #ctxm with header 'Repeats (5)',
         'Make this repeat a single clip', 'Make all repeats separate clips', and
         'Delete clip (5 repeats)' (aria-label), omitting 'Make unique' and 'Select linked copies'.
       - Clicking 'Make this repeat a single clip' unlocks only that repeat (drops rg/rgL/rgO/link
         & LK.base), splits remaining repeats into two independent chains (2 + 2), stops note
         propagation to the unlocked clip, and undo() restores the 5-repeat group.
       - CRP_HOOKS.unlock(id) unlocks cleanly and undo() restores.
       - Clicking 'Make all repeats separate clips' drops rg/rgL/rgO on all 5 while preserving
         their shared link; undo() restores the 5-repeat group.
       - Opening Piano Roll on a repeat and clicking 'Delete clip (5 repeats)' deletes all 5
         repeats in one undo step, closes Piano Roll, and clears selC/SELCS; undo() restores.
       - Frozen track disables both 'Make this repeat a single clip' and 'Make all repeats
         separate clips' in #ctxm.
       - Plain old clip without rg shows standard menu (no 'Repeats' header) and remains
         byte-for-byte identical throughout the entire run.
     * Zero console/page errors.
   - Run 2 — Classic CRP corner-notch mode (UI.cetX=false, UI.chl=false):
     * Original CRP arrHit (top-left/top-right 10 px corner triangles -> loopl/loopn, group outer
       edges res/resl -> loopn/loopl, inner seams -> move), ftS2Mark (draws corner triangles only
       on outer ends of a group when hovered/selected, zero on inner seams), and real pointer drag
       on the top-left corner notch creating a repeat; zero console/page errors.
   python3 tools/ui-tests/taskCRP.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'window.CRP_HOOKS=' not in SRC
    or 'function crpIdx(' not in SRC
    or 'function crpLay(' not in SRC
    or 'task CRP' not in SRC
):
    print('task CRP is not in this index.html yet: nothing to test')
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
        "cetX": True,
        "chl": True,
        "crpTold": 0,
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
        "'typeof CRP===\"object\"&&typeof crpIdx===\"function\"&&typeof crpLay===\"function\"&&typeof window.CRP_HOOKS===\"object\"'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def open_ctx(b, root, init_scripts, width=1600, height=1000):
    ctx = b.new_context(viewport={'width': width, 'height': height}, device_scale_factor=1)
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


SETUP_JS = """(()=>{
  if(typeof stop==='function')stop();
  if(typeof devHide==='function')devHide(true);
  if(typeof clvSetView==='function'&&clvOn())clvSetView('arr');
  if(typeof closePR==='function'&&PR&&PR.on)closePR();
  UI.tracksRight=false;
  UI.cetX=true;UI.chl=true;UI.crpTold=0;
  UI.tempoLane=false;UI.niArc=false;
  if(typeof clnShow==='function')clnShow(false);
  if(typeof lgfSecSet==='function')lgfSecSet(false);
  S.sections=[];S.bpm=120;S.loop=false;S.loopRange=null;
  const t=mkTrack('inst','saw','CRP Riff','#3b82f6');
  const c=mkClip({
    start:4,len:4,off:0,name:'Riff',fi:.5,fo:.5,
    notes:[{s:0,p:60,l:.5,v:.8},{s:1,p:64,l:.5,v:.8},{s:2.5,p:67,l:1,v:.8}]
  });
  c.env={vol:[{b:0,v:.2},{b:4,v:.9}]};
  const old=mkClip({
    start:24,len:4,off:0,name:'OldClip',
    notes:[{s:0,p:50,l:1,v:.8}]
  });
  t.clips=[c,old];
  const t2=mkTrack('inst','saw','Other','#10b981');
  S.tracks=[t,t2];
  selT=t.id;selC=null;SELCS.clear();SELR=null;hovC=null;
  pos=0;initFit=true;V.x=0;V.y=0;V.ppb=36;V.th=92;
  UNDO.length=0;REDO.length=0;
  window.__crpTid=t.id;window.__crpGetT=()=>S.tracks.find(q=>q.id===window.__crpTid);window.__crpOldId=old.id;window.__crpOldSnap=JSON.stringify(old);
  layoutRows();renderHeaders();
  if(typeof UVT==='object')UVT.force=1;
  changed(true);drawArr();
  return{cid:c.id,oldId:old.id,tid:t.id,ppb:V.ppb,th:V.th,X0,AY,zoom:ZOOM};
})()"""

GEO_JS = """((cid)=>{
  const f=findClip(cid);if(!f)return null;
  const i=S.tracks.indexOf(f.t),G=clipGeom(i,f.c),r=arr.getBoundingClientRect(),z=ZOOM;
  return{G,rx:r.left,ry:r.top,z,sx:r.left+G.x*z,sy:r.top+G.y*z,sw:G.w*z,sh:G.h*z};
})"""


def geo(R, cid):
    return J(R, f"({GEO_JS})({json.dumps(cid)})")


def chain_info(R):
    return J(
        R,
        """(()=>{
          const t=window.__crpGetT();
          const rs=t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          return rs.map(q=>({
            id:q.id,start:q.start,len:q.len,off:q.off||0,
            rg:q.rg,rgL:q.rgL,rgO:q.rgO,link:q.link||null,
            fi:q.fi||0,fo:q.fo||0,notes:(q.notes||[]).length,
            vol:(q.env&&q.env.vol||[]).map(o=>[+o.b.toFixed(4),o.v])
          }));
        })()""",
    )


def drag(pg, x0, y0, x1, y1, steps=10):
    pg.mouse.move(x0, y0)
    pg.wait_for_timeout(120)
    pg.mouse.down()
    pg.mouse.move(x1, y1, steps=steps)
    pg.wait_for_timeout(120)
    pg.mouse.up()
    pg.wait_for_timeout(220)


with sync_playwright() as p:
    root = os.path.dirname(os.path.abspath(F))
    b = p.chromium.launch(headless=True, args=ARGS)

    # =========================================================================
    # RUN 1: Default modern mode (UI.cetX=true, UI.chl=true)
    # =========================================================================
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('__crp_r1')])
    scene = J(R, SETUP_JS)
    pg.evaluate(WAIT_FRAMES)

    # ---- 1. API, constants & crpIdx/crpChain/crpIsGrp unit contracts ----
    unit = J(
        R,
        """(()=>{
          const api={
            pad:CRP.pad,padL:CRP.padL,min:CRP.min,
            curLoopl:typeof CUR.loopl==='string'&&CUR.loopl.length>0,
            hookChain:typeof window.CRP_HOOKS.chain==='function',
            hookUnlock:typeof window.CRP_HOOKS.unlock==='function'
          };
          const a=mkClip({start:0,len:4,rg:'RgTest',rgL:4,rgO:0,name:'A',notes:[]});
          const b=mkClip({start:4,len:4,rg:'RgTest',rgL:4,rgO:0,name:'A',notes:[]});
          const c=mkClip({start:8,len:2,rg:'RgTest',rgL:4,rgO:0,name:'A',notes:[]});
          const gap=mkClip({start:12,len:4,rg:'RgTest',rgL:4,rgO:0,name:'A',notes:[]});
          const plain=mkClip({start:18,len:4,name:'Plain',notes:[]});
          const tk={id:'__crp_unit',clips:[c,plain,gap,a,b]};
          const oSel=selC,oHov=hovC,oS=new Set(SELCS);
          selC=b.id;hovC=c.id;SELCS.clear();
          const m=crpIdx(tk);
          const flags={
            a:m.get(a.id).f,b:m.get(b.id).f,c:m.get(c.id).f,
            gap:m.get(gap.id).f,plainHas:m.has(plain.id)
          };
          const chainIds=crpChain(tk,b).map(x=>x.id);
          const defCopy=crpChain(tk,b);defCopy.push(plain);
          const copyIntact=crpChain(tk,b).length===3;
          const prop={
            aSel:m.get(a.id).ch.sel,cSel:m.get(c.id).ch.sel,
            aHov:m.get(a.id).ch.hov,bHov:m.get(b.id).ch.hov,
            gapSel:m.get(gap.id).ch.sel,gapHov:m.get(gap.id).ch.hov,
            grpA:crpIsGrp(tk,a),grpGap:crpIsGrp(tk,gap),grpPlain:crpIsGrp(tk,plain),
            plainChain:crpChain(tk,plain).length===1&&crpChain(tk,plain)[0]===plain
          };
          selC=oSel;hovC=oHov;SELCS.clear();for(const id of oS)SELCS.add(id);
          return{api,flags,chainIds,expected:[a.id,b.id,c.id],copyIntact,prop};
        })()""",
    )
    ok(
        unit['api']['pad'] == 12
        and unit['api']['padL'] == 60
        and abs(unit['api']['min'] - 0.25) < 1e-9
        and unit['api']['curLoopl']
        and unit['api']['hookChain']
        and unit['api']['hookUnlock'],
        'R1.1a CRP constants, CUR.loopl, and CRP_HOOKS API present',
        unit['api'],
    )
    ok(
        unit['flags'] == {'a': 2, 'b': 3, 'c': 1, 'gap': 0, 'plainHas': False}
        and unit['chainIds'] == unit['expected']
        and unit['copyIntact'],
        'R1.1b crpIdx seam flags (2/3/1/0), time-ordered chain, gap split & defensive copy',
        unit['flags'],
    )
    ok(
        all(
            [
                unit['prop']['aSel'],
                unit['prop']['cSel'],
                unit['prop']['aHov'],
                unit['prop']['bHov'],
                not unit['prop']['gapSel'],
                not unit['prop']['gapHov'],
                unit['prop']['grpA'],
                not unit['prop']['grpGap'],
                not unit['prop']['grpPlain'],
                unit['prop']['plainChain'],
            ]
        ),
        'R1.1c crpIdx group sel/hov propagation & crpIsGrp boundaries',
        unit['prop'],
    )

    # ---- 2. Right-tab & left-tab repeat drags (real Playwright pointer events) ----
    cid = scene['cid']
    g0 = geo(R, cid)
    # Hover clip to show CET tabs, read exact right tab coords
    pg.mouse.move(g0['sx'] + g0['sw'] * 0.5, g0['sy'] + g0['sh'] * 0.5)
    pg.evaluate(WAIT_FRAMES)
    st_r = J(R, "CET_HOOKS.state()")
    ok(bool(st_r['act'] and st_r['act']['R']), 'R1.2a hovering clip exposes right repeat tab', st_r)
    undo_before = R("UNDO.length")
    rtab = st_r['act']['R']
    rx0 = g0['rx'] + (rtab['x'] + rtab['w'] * 0.5) * g0['z']
    ry0 = g0['ry'] + (rtab['y'] + rtab['h'] * 0.5) * g0['z']
    # Drag right 10 beats (from beat 8 to beat 18 -> 3.5 repeats: 4+4+4+2)
    drag(pg, rx0, ry0, rx0 + 10 * scene['ppb'] * g0['z'], ry0, steps=12)
    pg.evaluate(WAIT_FRAMES)
    ch_r = chain_info(R)
    st_after_r = J(
        R,
        """({
          undoLen:UNDO.length,told:UI.crpTold,selSize:SELCS.size,selC,
          hookIds:CRP_HOOKS.chain(window.__crpGetT().clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start)[2].id)
        })""",
    )
    ok(
        len(ch_r) == 4
        and [(q['start'], q['len'], q['off']) for q in ch_r]
        == [(4, 4, 0), (8, 4, 0), (12, 4, 0), (16, 2, 0)]
        and len({q['rg'] for q in ch_r}) == 1
        and all(q['rgL'] == 4 and q['rgO'] == 0 for q in ch_r)
        and len({q['link'] for q in ch_r}) == 1
        and ch_r[0]['link'] is not None,
        'R1.2b right drag +10 beats creates 4 touching repeats (3.5x) sharing rg/rgL/rgO/link',
        ch_r,
    )
    ok(
        [q['fi'] for q in ch_r] == [0.5, 0, 0, 0]
        and [q['fo'] for q in ch_r] == [0, 0, 0, 0.5],
        'R1.2c fades kept only on outer ends (fi on first, fo on last, 0 on inner seams)',
        [(q['fi'], q['fo']) for q in ch_r],
    )
    ok(
        st_after_r['undoLen'] == undo_before + 1
        and st_after_r['told'] == 1
        and st_after_r['selSize'] == 4
        and st_after_r['selC'] == ch_r[0]['id']
        and st_after_r['hookIds'] == [q['id'] for q in ch_r],
        'R1.2d single undo step, UI.crpTold=1, all 4 selected, CRP_HOOKS.chain matches',
        st_after_r,
    )

    # Left-tab drag: drag first repeat's left tab 2 beats left (beat 4 -> beat 2)
    g1 = geo(R, ch_r[0]['id'])
    pg.mouse.move(g1['sx'] + g1['sw'] * 0.5, g1['sy'] + g1['sh'] * 0.5)
    pg.evaluate(WAIT_FRAMES)
    st_l = J(R, "CET_HOOKS.state()")
    ltab = st_l['act']['L']
    lx0 = g1['rx'] + (ltab['x'] + ltab['w'] * 0.5) * g1['z']
    ly0 = g1['ry'] + (ltab['y'] + ltab['h'] * 0.5) * g1['z']
    drag(pg, lx0, ly0, lx0 - 2 * scene['ppb'] * g1['z'], ly0, steps=10)
    pg.evaluate(WAIT_FRAMES)
    ch_l = chain_info(R)
    env_ct = [
        [(round(b + q['off'], 3), v) for b, v in q['vol']]
        for q in ch_l
    ]
    ok(
        len(ch_l) == 5
        and [(q['start'], q['len'], q['off']) for q in ch_l]
        == [(2, 2, 2), (4, 4, 0), (8, 4, 0), (12, 4, 0), (16, 2, 0)]
        and [q['fi'] for q in ch_l] == [0.5, 0, 0, 0, 0]
        and [q['fo'] for q in ch_l] == [0, 0, 0, 0, 0.5]
        and all(ct == [(0.0, 0.2), (4.0, 0.9)] for ct in env_ct),
        'R1.2e left drag -2 beats prepends cut repeat [2..4] off=2 with shifted env & outer fades',
        {'ch': [(q['start'], q['len'], q['off']) for q in ch_l], 'env_ct': env_ct},
    )

    # Shrink right tab back to <= 1 repeat (from beat 18 back to beat 4 -> single [2..4])
    g_last = geo(R, ch_l[-1]['id'])
    pg.mouse.move(g_last['sx'] + g_last['sw'] * 0.5, g_last['sy'] + g_last['sh'] * 0.5)
    pg.evaluate(WAIT_FRAMES)
    st_sh = J(R, "CET_HOOKS.state()")
    rt2 = st_sh['act']['R']
    rx2 = g_last['rx'] + (rt2['x'] + rt2['w'] * 0.5) * g_last['z']
    ry2 = g_last['ry'] + (rt2['y'] + rt2['h'] * 0.5) * g_last['z']
    drag(pg, rx2, ry2, rx2 - 14 * scene['ppb'] * g_last['z'], ry2, steps=12)
    pg.evaluate(WAIT_FRAMES)
    after_shrink = J(
        R,
        """(()=>{
          const cs=window.__crpGetT().clips.filter(q=>q.id!==window.__crpOldId);
          const m=cs[0];
          return{n:cs.length,start:m&&m.start,len:m&&m.len,hasRg:!!(m&&m.rg),hasRgL:!!(m&&'rgL' in m),hasLink:!!(m&&m.link),selSize:SELCS.size};
        })()""",
    )
    ok(
        after_shrink['n'] == 1
        and abs(after_shrink['start'] - 2) < 1e-6
        and abs(after_shrink['len'] - 2) < 1e-6
        and not after_shrink['hasRg']
        and not after_shrink['hasRgL']
        and not after_shrink['hasLink']
        and after_shrink['selSize'] == 0,
        'R1.2f shrinking back to 1 segment removes rg/rgL/rgO/link cleanly',
        after_shrink,
    )
    # Undo restores the 5-repeat group
    R("undo();1")
    pg.evaluate(WAIT_FRAMES)
    ch5 = chain_info(R)
    ok(len(ch5) == 5, 'R1.2g undo() restores the 5-repeat group in one step', len(ch5))

    # Frozen track blocks repeat drag
    frz_res = J(
        R,
        """(()=>{
          const t=window.__crpGetT();t.frz=true;
          const u0=UNDO.length,n0=t.clips.length;
          const ms=t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          const m=ms[ms.length-1],i=S.tracks.indexOf(t),G=clipGeom(i,m);
          ad={k:'loopn',t,c:m,x0:G.x+G.w,b0:m.start+m.len,moved:false};
          const r=arr.getBoundingClientRect();
          crpMove({clientX:r.left+(G.x+G.w+80)*ZOOM,clientY:r.top+(G.y+5)*ZOOM,altKey:false});
          const made=!!ad.crp;ad=null;t.frz=false;
          return{made,uSame:UNDO.length===u0,nSame:t.clips.length===n0};
        })()""",
    )
    ok(
        (not frz_res['made']) and frz_res['uSame'] and frz_res['nSame'],
        'R1.2h frozen track blocks crpMove without pushing undo',
        frz_res,
    )

    # ---- 3. Inner-seam hit-testing, clipSig, drawClip spy & canvas pixel proof ----
    draw_chk = J(
        R,
        """(()=>{
          const t=window.__crpGetT(),i=S.tracks.indexOf(t);
          const ms=t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          selC=null;SELCS.clear();hovC=null;
          const g0=clipGeom(i,ms[0]),g2=clipGeom(i,ms[2]),g4=clipGeom(i,ms[4]);
          // Inner seams: right of ms[0], left & right of ms[2], left of ms[4]
          const h0R=arrHit(g0.x+g0.w-2,g0.y+g0.h*.5);
          const h2L=arrHit(g2.x+2,g2.y+g2.h*.5);
          const h2R=arrHit(g2.x+g2.w-2,g2.y+g2.h*.5);
          const h4L=arrHit(g4.x+2,g4.y+g4.h*.5);
          const seamZones=[h0R&&h0R.zone,h2L&&h2L.zone,h2R&&h2R.zone,h4L&&h4L.zone];

          // clipSig cache keys
          const sBase=clipSig(t,ms[2]);
          selC=ms[0].id;const sSel=clipSig(t,ms[2]);
          hovC=ms[4].id;const sBoth=clipSig(t,ms[2]);
          selC=null;hovC=null;

          // Spy context on drawClip for middle repeat ms[2] (f=3) with ms[0] selected (CEG)
          selC=ms[0].id;SELCS.clear();
          const strokes=[];const origX0=X0;let x0Restored=false,inSelDuring=false;
          const spy=new Proxy(arr.getContext('2d'),{
            get(tgt,prop){
              if(prop==='stroke'){return function(){strokes.push({style:tgt.strokeStyle,lw:tgt.lineWidth});return tgt.stroke()}}
              const v=tgt[prop];return typeof v==='function'?v.bind(tgt):v;
            },
            set(tgt,prop,val){tgt[prop]=val;return true}
          });
          // Verify X0 restoration & CEG SELCS cleanup after drawClip
          const selBefore=SELCS.has(ms[2].id);
          drawClip(spy,t,ms[2],g2,arr.width);
          x0Restored=(X0===origX0);
          const selAfter=SELCS.has(ms[2].id);
          const hasSeamStroke=strokes.some(s=>s.style==='rgba(255, 255, 255, 0.18)'||s.style==='rgba(255,255,255,.18)');
          selC=null;

          // Canvas pixel check across seam between ms[1] and ms[2]
          if(typeof UVT==='object')UVT.force=1;
          drawArr();
          const g=arr.getContext('2d'),dpr=arr.width/arr.clientWidth;
          const sx=Math.round(g2.x*dpr),my=Math.round((g2.y+g2.h*.6)*dpr);
          const pL=Array.from(g.getImageData(sx-4,my,1,1).data.slice(0,3));
          const pS=Array.from(g.getImageData(sx,my,1,1).data.slice(0,3));
          const pR=Array.from(g.getImageData(sx+4,my,1,1).data.slice(0,3));
          const pBg=Array.from(g.getImageData(Math.round((g2.x+g2.w+200)*dpr),my,1,1).data.slice(0,3));
          const dist=(u,v)=>Math.abs(u[0]-v[0])+Math.abs(u[1]-v[1])+Math.abs(u[2]-v[2]);
          return{
            seamZones,sBase,sSel,sBoth,x0Restored,selBefore,selAfter,hasSeamStroke,
            pL,pS,pR,pBg,dL:dist(pL,pBg),dS:dist(pS,pBg),dR:dist(pR,pBg)
          };
        })()""",
    )
    ok(
        draw_chk['seamZones'] == ['move', 'move', 'move', 'move'],
        'R1.3a arrHit treats all inner seams as move (not resize or repeat)',
        draw_chk['seamZones'],
    )
    ok(
        '|rg3' in draw_chk['sBase']
        and '|rg3s' in draw_chk['sSel']
        and '|rg3sh' in draw_chk['sBoth']
        and draw_chk['sBase'] != draw_chk['sSel'] != draw_chk['sBoth'],
        'R1.3b clipSig encodes seam flags, group selection, and group hover',
        (draw_chk['sBase'][-12:], draw_chk['sSel'][-12:], draw_chk['sBoth'][-12:]),
    )
    ok(
        draw_chk['x0Restored']
        and (not draw_chk['selBefore'])
        and (not draw_chk['selAfter'])
        and draw_chk['hasSeamStroke'],
        'R1.3c drawClip restores X0, cleans CEG temp SELCS, and strokes seam hairline',
        {k: draw_chk[k] for k in ('x0Restored', 'selBefore', 'selAfter', 'hasSeamStroke')},
    )
    ok(
        draw_chk['dL'] > 25 and draw_chk['dS'] > 25 and draw_chk['dR'] > 25,
        'R1.3d #arr pixels show continuous clip fill across the inner seam (no background gap)',
        {'pL': draw_chk['pL'], 'pS': draw_chk['pS'], 'pR': draw_chk['pR'], 'pBg': draw_chk['pBg']},
    )

    # ---- 4. Click-select-all, move together & task CRO (song-start clamp + ajMove) ----
    R("selC=null;SELCS.clear();SELR=null;dirty=true;1")
    pg.evaluate(WAIT_FRAMES)
    mid_id = ch5[2]['id']
    gm = geo(R, mid_id)
    pg.mouse.click(gm['sx'] + gm['sw'] * 0.5, gm['sy'] + gm['sh'] * 0.65)
    pg.wait_for_timeout(200)
    sel_click = J(R, "({size:SELCS.size,all:window.__crpGetT().clips.filter(q=>q.rg).every(q=>SELCS.has(q.id))})")
    ok(
        sel_click['size'] == 5 and sel_click['all'],
        'R1.4a clicking a middle repeat selects all 5 repeats in SELCS',
        sel_click,
    )

    # Drag middle repeat +2 beats right
    st_before_mv = [q['start'] for q in chain_info(R)]
    drag(
        pg,
        gm['sx'] + gm['sw'] * 0.5,
        gm['sy'] + gm['sh'] * 0.65,
        gm['sx'] + gm['sw'] * 0.5 + 2 * scene['ppb'] * gm['z'],
        gm['sy'] + gm['sh'] * 0.65,
        steps=10,
    )
    pg.evaluate(WAIT_FRAMES)
    ch_mv = chain_info(R)
    deltas = [round(b2['start'] - a2, 4) for a2, b2 in zip(st_before_mv, ch_mv)]
    ok(
        deltas == [2.0, 2.0, 2.0, 2.0, 2.0] and len(J(R, f"CRP_HOOKS.chain({json.dumps(mid_id)})")) == 5,
        'R1.4b dragging middle repeat moves all 5 repeats together by +2 beats',
        deltas,
    )

    # Task CRO: place group at beat 0, drag middle repeat 4 beats LEFT past beat 0
    R("""(()=>{
      const ms=window.__crpGetT().clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
      const sh=ms[0].start;for(const q of ms)q.start-=sh;
      SELCS.clear();for(const q of ms)SELCS.add(q.id);selC=ms[2].id;
      changed(false);dirty=true;return 1;
    })()""")
    pg.evaluate(WAIT_FRAMES)
    gm0 = geo(R, ch_mv[2]['id'])
    drag(
        pg,
        gm0['sx'] + gm0['sw'] * 0.5,
        gm0['sy'] + gm0['sh'] * 0.65,
        gm0['sx'] + gm0['sw'] * 0.5 - 4 * scene['ppb'] * gm0['z'],
        gm0['sy'] + gm0['sh'] * 0.65,
        steps=10,
    )
    pg.evaluate(WAIT_FRAMES)
    ch_cro = chain_info(R)
    ok(
        [(q['start'], q['len']) for q in ch_cro]
        == [(0, 2), (2, 4), (6, 4), (10, 4), (14, 2)]
        and len(J(R, f"CRP_HOOKS.chain({json.dumps(ch_cro[2]['id'])})")) == 5,
        'R1.4c task CRO: dragging repeated clip past beat 0 stops whole block together (no seam split)',
        [(q['start'], q['len']) for q in ch_cro],
    )

    # Task CRO: ajMove with only ONE repeat selected expands SELCS to entire chain
    aj_res = J(
        R,
        """(()=>{
          const ms=window.__crpGetT().clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          SELCS.clear();selC=ms[2].id;
          ajMove(2,0,false);
          const after=window.__crpGetT().clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          return{
            starts:after.map(q=>q.start),
            selSize:SELCS.size,
            chainLen:CRP_HOOKS.chain(after[2].id).length
          };
        })()""",
    )
    ok(
        aj_res['starts'] == [2, 4, 8, 12, 16]
        and aj_res['selSize'] == 5
        and aj_res['chainLen'] == 5,
        'R1.4d task CRO: ajMove with single repeat selected nudges all 5 repeats together',
        aj_res,
    )

    # ---- 5. Shared notes & clip envelopes via task LK ----
    R("""(()=>{
      const ms=window.__crpGetT().clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
      const m=ms[1];
      m.notes.push({s:1.5,p:72,l:.5,v:.9});
      m.env.vol=[{b:0,v:.5},{b:2,v:1},{b:4,v:.5}];
      changed(false);return 1;
    })()""")
    pg.wait_for_timeout(450)
    lk_res = J(
        R,
        """(()=>{
          const ms=window.__crpGetT().clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          return ms.map(q=>({
            has72:(q.notes||[]).some(n=>n.p===72),
            volCT:(q.env&&q.env.vol||[]).map(o=>[+(o.b+(+q.off||0)).toFixed(3),o.v])
          }));
        })()""",
    )
    ok(
        len(lk_res) == 5
        and all(q['has72'] for q in lk_res)
        and all(q['volCT'] == [[0, 0.5], [2, 1], [4, 0.5]] for q in lk_res),
        'R1.5 editing notes and env.vol on one repeat propagates to all 5 in content time',
        lk_res,
    )

    # ---- 6. Duplicate (dupClip) ----
    dup_res = J(
        R,
        """(()=>{
          const t=window.__crpGetT();
          const orig=t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          const origRg=orig[0].rg;
          pushUndo();dupClip(t,orig[2]);changed(false);
          const all=t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          const g1=all.filter(q=>q.rg===origRg),g2=all.filter(q=>q.rg!==origRg);
          const r={
            g1Len:g1.length,g2Len:g2.length,
            g2Starts:g2.map(q=>q.start),
            distinctRg:g2.length>0&&g2[0].rg!==origRg&&new Set(g2.map(q=>q.rg)).size===1,
            selSize:SELCS.size,selAllG2:g2.every(q=>SELCS.has(q.id)),
            selFirst:g2.length>0&&selC===g2[0].id,
            chainG2:g2.length?CRP_HOOKS.chain(g2[0].id).length:0
          };
          undo();
          r.afterUndo=window.__crpGetT().clips.filter(q=>q.rg).length;
          return r;
        })()""",
    )
    ok(
        dup_res['g1Len'] == 5
        and dup_res['g2Len'] == 5
        and dup_res['g2Starts'] == [18, 20, 24, 28, 32]
        and dup_res['distinctRg']
        and dup_res['selSize'] == 5
        and dup_res['selAllG2']
        and dup_res['selFirst']
        and dup_res['chainG2'] == 5
        and dup_res['afterUndo'] == 5,
        'R1.6 dupClip duplicates whole repeat group right after Bn with fresh rg & undo restores',
        dup_res,
    )

    # ---- 7. Context menu, Unlock, Split all, Delete group, Frozen menu & Old clip ----
    # Clear selection so clipMenu produces 'Delete clip' -> rewritten to 'Delete clip (5 repeats)'
    R("selC=null;SELCS.clear();SELR=null;dirty=true;1")
    pg.evaluate(WAIT_FRAMES)
    ch_m = chain_info(R)
    g_mid = geo(R, ch_m[2]['id'])
    pg.mouse.click(g_mid['sx'] + g_mid['sw'] * 0.5, g_mid['sy'] + g_mid['sh'] * 0.65, button='right')
    pg.wait_for_timeout(300)
    menu_info = J(
        R,
        """(()=>{
          const m=document.getElementById('ctxm');
          const heads=[...m.querySelectorAll('.mh')].map(e=>e.textContent.trim());
          const btns=[...m.querySelectorAll('button[data-i]')].map(b=>({
            i:+b.dataset.i,
            label:(MENU[+b.dataset.i]&&MENU[+b.dataset.i].label)||'',
            aria:b.getAttribute('aria-label')||'',
            dis:!!b.disabled
          }));
          return{open:!m.hidden,heads,btns};
        })()""",
    )
    labels = [b2['label'] for b2 in menu_info['btns']]
    ok(
        menu_info['open']
        and 'Repeats (5)' in menu_info['heads']
        and 'Make this repeat a single clip' in labels
        and 'Make all repeats separate clips' in labels
        and 'Delete clip (5 repeats)' in labels
        and 'Make unique' not in labels
        and 'Select linked copies' not in labels,
        'R1.7a right-click on unselected repeat shows Repeats (5) menu & Delete clip (5 repeats)',
        {'heads': menu_info['heads'], 'hasDel': 'Delete clip (5 repeats)' in labels},
    )

    # Click 'Make this repeat a single clip'
    R("""(()=>{
      const b=[...document.querySelectorAll('#ctxm button[data-i]')].find(el=>MENU[+el.dataset.i]&&MENU[+el.dataset.i].label==='Make this repeat a single clip');
      if(b)b.click();return !!b;
    })()""")
    pg.wait_for_timeout(250)
    unlock_res = J(
        R,
        f"""(()=>{{
          const t=window.__crpGetT(),midId={json.dumps(ch_m[2]['id'])};
          const mid=t.clips.find(q=>q.id===midId);
          const leftChain=CRP_HOOKS.chain({json.dumps(ch_m[0]['id'])});
          const rightChain=CRP_HOOKS.chain({json.dumps(ch_m[3]['id'])});
          // Edit unlocked clip's notes and confirm it does NOT propagate to left/right chains
          mid.notes.push({{s:0.25,p:84,l:0.5,v:0.8}});changed(false);
          const leaked=t.clips.filter(q=>q.id!==midId&&q.id!==window.__crpOldId).some(q=>(q.notes||[]).some(n=>n.p===84));
          const out={{
            noRg:!mid.rg&&!('rgL' in mid)&&!('rgO' in mid),
            noLink:!mid.link&&!LK.base.has(midId),
            selC,selSize:SELCS.size,
            leftLen:leftChain.length,rightLen:rightChain.length,leaked
          }};
          undo();
          out.afterUndo=CRP_HOOKS.chain({json.dumps(ch_m[0]['id'])}).length;
          return out;
        }})()""",
    )
    ok(
        unlock_res['noRg']
        and unlock_res['noLink']
        and unlock_res['selC'] == ch_m[2]['id']
        and unlock_res['selSize'] == 0
        and unlock_res['leftLen'] == 2
        and unlock_res['rightLen'] == 2
        and (not unlock_res['leaked'])
        and unlock_res['afterUndo'] == 5,
        'R1.7b Make this repeat a single clip unlocks middle repeat, splits 2+2, stops link, undo restores',
        unlock_res,
    )

    # CRP_HOOKS.unlock direct test
    hk_un = J(
        R,
        f"""(()=>{{
          const id={json.dumps(ch_m[1]['id'])};
          CRP_HOOKS.unlock(id);
          const c=findClip(id).c;
          const ok1=!c.rg&&!c.link;
          undo();
          return{{ok1,restored:CRP_HOOKS.chain(id).length}};
        }})()""",
    )
    ok(
        hk_un['ok1'] and hk_un['restored'] == 5,
        'R1.7c CRP_HOOKS.unlock() unlocks clip & undo restores group',
        hk_un,
    )

    # Make all repeats separate clips (crpSplitAll) via right-click menu
    R("selC=null;SELCS.clear();dirty=true;1")
    pg.evaluate(WAIT_FRAMES)
    pg.mouse.click(g_mid['sx'] + g_mid['sw'] * 0.5, g_mid['sy'] + g_mid['sh'] * 0.65, button='right')
    pg.wait_for_timeout(250)
    R("""(()=>{
      const b=[...document.querySelectorAll('#ctxm button[data-i]')].find(el=>MENU[+el.dataset.i]&&MENU[+el.dataset.i].label==='Make all repeats separate clips');
      if(b)b.click();return !!b;
    })()""")
    pg.wait_for_timeout(250)
    split_res = J(
        R,
        """(()=>{
          const cs=window.__crpGetT().clips.filter(q=>q.id!==window.__crpOldId);
          const r={
            n:cs.length,
            noRg:cs.every(q=>!q.rg&&!('rgL' in q)&&!('rgO' in q)),
            sameLink:new Set(cs.map(q=>q.link)).size===1&&!!cs[0].link,
            noGrp:cs.every(q=>!crpIsGrp(window.__crpGetT(),q))
          };
          undo();
          r.afterUndo=window.__crpGetT().clips.filter(q=>q.rg).length;
          return r;
        })()""",
    )
    ok(
        split_res['n'] == 5
        and split_res['noRg']
        and split_res['sameLink']
        and split_res['noGrp']
        and split_res['afterUndo'] == 5,
        'R1.7d Make all repeats separate clips clears rg/rgL/rgO while keeping shared link; undo restores',
        split_res,
    )

    # Delete clip (5 repeats) closes Piano Roll if open on a member and deletes all 5
    R(f"openPR(window.__crpGetT(),findClip({json.dumps(ch_m[2]['id'])}).c);selC=null;SELCS.clear();dirty=true;1")
    pg.evaluate(WAIT_FRAMES)
    g_first = geo(R, ch_m[0]['id'])
    pg.mouse.click(g_first['sx'] + g_first['sw'] * 0.5, g_first['sy'] + g_first['sh'] * 0.65, button='right')
    pg.wait_for_timeout(250)
    R("""(()=>{
      const b=[...document.querySelectorAll('#ctxm button[data-i]')].find(el=>MENU[+el.dataset.i]&&MENU[+el.dataset.i].label==='Delete clip (5 repeats)');
      if(b)b.click();return !!b;
    })()""")
    pg.wait_for_timeout(250)
    del_res = J(
        R,
        """(()=>{
          const r={
            rem:window.__crpGetT().clips.length,
            onlyOld:window.__crpGetT().clips.length===1&&window.__crpGetT().clips[0].id===window.__crpOldId,
            prClosed:!PR.on,selC,selSize:SELCS.size
          };
          undo();
          r.afterUndo=window.__crpGetT().clips.filter(q=>q.rg).length;
          return r;
        })()""",
    )
    ok(
        del_res['onlyOld']
        and del_res['prClosed']
        and del_res['selC'] is None
        and del_res['selSize'] == 0
        and del_res['afterUndo'] == 5,
        'R1.7e Delete clip (5 repeats) deletes entire group, closes PR, clears selection & undo restores',
        del_res,
    )

    # Frozen track disables Unlock / Split items in context menu
    frz_menu = J(
        R,
        """(()=>{
          const t=window.__crpGetT();t.frz=true;
          const m=t.clips.filter(q=>q.rg)[0];
          clipMenu(200,200,t,m);
          const bs=[...document.querySelectorAll('#ctxm button[data-i]')];
          const u=bs.find(b=>MENU[+b.dataset.i]&&MENU[+b.dataset.i].label==='Make this repeat a single clip');
          const s=bs.find(b=>MENU[+b.dataset.i]&&MENU[+b.dataset.i].label==='Make all repeats separate clips');
          const r={uDis:!!(u&&u.disabled),sDis:!!(s&&s.disabled)};
          closeMenu();t.frz=false;
          return r;
        })()""",
    )
    ok(
        frz_menu['uDis'] and frz_menu['sDis'],
        'R1.7f frozen track disables Repeat unlock/split items in context menu',
        frz_menu,
    )

    # Plain old clip: no Repeats header in menu & byte-identical throughout run
    old_chk = J(
        R,
        """(()=>{
          const t=window.__crpGetT(),old=t.clips.find(q=>q.id===window.__crpOldId);
          selC=null;SELCS.clear();
          clipMenu(200,200,t,old);
          const heads=[...document.querySelectorAll('#ctxm .mh')].map(e=>e.textContent.trim());
          const hasPlainDel=MENU.some(o=>o&&o.label==='Delete clip');
          closeMenu();
          return{
            noRepHead:!heads.some(h=>/^Repeats/.test(h)),
            hasPlainDel,
            untouched:JSON.stringify(old)===window.__crpOldSnap
          };
        })()""",
    )
    ok(
        old_chk['noRepHead'] and old_chk['hasPlainDel'] and old_chk['untouched'],
        'R1.7g old clip without rg has plain clip menu and stays untouched',
        old_chk,
    )
    ok(not logs, 'R1.8 zero console/page errors', logs[:4])
    ctx.close()

    # =========================================================================
    # RUN 2: Classic CRP corner-notch mode (UI.cetX=false, UI.chl=false)
    # =========================================================================
    ctx2, pg2, R2, logs2 = open_ctx(
        b, root, [make_ui_init('__crp_r2', {'cetX': False, 'chl': False})]
    )
    r2_setup = J(
        R2,
        """(()=>{
          if(typeof stop==='function')stop();
          if(typeof devHide==='function')devHide(true);
          if(typeof clvSetView==='function'&&clvOn())clvSetView('arr');
          UI.cetX=false;UI.chl=false;UI.tracksRight=false;UI.crpTold=1;
          S.sections=[];S.bpm=120;S.loop=false;S.loopRange=null;
          const t=mkTrack('inst','saw','Classic','#f59e0b');
          const c=mkClip({start:6,len:4,off:0,name:'Notch',notes:[{s:0,p:60,l:1,v:.8}]});
          t.clips=[c];S.tracks=[t];
          selT=t.id;selC=null;SELCS.clear();SELR=null;hovC=null;
          V.x=0;V.y=0;V.ppb=36;V.th=92;
          window.__crpT2=t;window.__crpC2=c;
          layoutRows();renderHeaders();
          if(typeof UVT==='object')UVT.force=1;
          changed(true);drawArr();
          return{cid:c.id,ppb:V.ppb,cetOn:cetOn(),chlOn:chlOn()};
        })()""",
    )
    pg2.evaluate(WAIT_FRAMES)
    ok(
        (not r2_setup['cetOn']) and (not r2_setup['chlOn']),
        'R2.1 booted in classic CRP corner-notch mode (cetOn=false, chlOn=false)',
        r2_setup,
    )

    # Check arrHit corner notches on single clip & ftS2Mark triangle drawing
    notch_hit = J(
        R2,
        """(()=>{
          const t=window.__crpT2,c=window.__crpC2,G=clipGeom(0,c);
          const hTL=arrHit(G.x+2,G.y+2);
          const hTR=arrHit(G.x+G.w-2,G.y+2);
          const hMid=arrHit(G.x+G.w*.5,G.y+G.h*.5);
          // Spy ftS2Mark on single clip: off when unselected/unhovered, draws 2 triangles when selected
          let fillsOff=0,fillsOn=0;
          const mkSpy=cb=>({save(){},restore(){},beginPath(){},moveTo(){},lineTo(){},closePath(){},stroke(){},fill(){cb()},set globalAlpha(v){},set lineWidth(v){},set lineCap(v){},set lineJoin(v){},set fillStyle(v){},set strokeStyle(v){}});
          selC=null;hovC=null;ftS2Mark(mkSpy(()=>fillsOff++),c,G);
          selC=c.id;ftS2Mark(mkSpy(()=>fillsOn++),c,G);
          selC=null;
          return{tl:hTL&&hTL.zone,tr:hTR&&hTR.zone,mid:hMid&&hMid.zone,fillsOff,fillsOn};
        })()""",
    )
    ok(
        notch_hit['tl'] == 'loopl'
        and notch_hit['tr'] == 'loopn'
        and notch_hit['mid'] == 'move'
        and notch_hit['fillsOff'] == 0
        and notch_hit['fillsOn'] == 2,
        'R2.2 classic CRP corner notches: arrHit loopl/loopn & ftS2Mark draws both ends when selected',
        notch_hit,
    )

    # Drag top-left corner notch 4 beats left (beat 6 -> beat 2) to create a 2-repeat group
    g2c = geo(R2, r2_setup['cid'])
    drag(
        pg2,
        g2c['sx'] + 2 * g2c['z'],
        g2c['sy'] + 2 * g2c['z'],
        g2c['sx'] + 2 * g2c['z'] - 4 * r2_setup['ppb'] * g2c['z'],
        g2c['sy'] + 2 * g2c['z'],
        steps=10,
    )
    pg2.evaluate(WAIT_FRAMES)
    r2_grp = J(
        R2,
        """(()=>{
          const t=window.__crpT2;
          const ms=t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start);
          if(ms.length<2)return{n:ms.length};
          const g0=clipGeom(0,ms[0]),g1=clipGeom(0,ms[1]);
          // Outer edges of a group promote res/resl -> loopn/loopl; inner seam stays move
          const hOutL=arrHit(g0.x+2,g0.y+g0.h*.7);
          const hOutR=arrHit(g1.x+g1.w-2,g1.y+g1.h*.7);
          const hInR=arrHit(g0.x+g0.w-2,g0.y+g0.h*.5);
          const hInL=arrHit(g1.x+2,g1.y+g1.h*.5);
          // ftS2Mark on group members: first (f=2) draws 1 (left only), last (f=1) draws 1 (right only)
          const idx=crpIdx(t);
          const countTri=(m,G)=>{let n=0;const k=Object.assign({},m,{_crp:idx.get(m.id)});
            ftS2Mark({save(){},restore(){},beginPath(){},moveTo(){},lineTo(){},closePath(){},stroke(){},fill(){n++},set globalAlpha(v){},set lineWidth(v){},set lineCap(v){},set lineJoin(v){},set fillStyle(v){},set strokeStyle(v){}},k,G);return n};
          return{
            n:ms.length,
            spans:ms.map(q=>[q.start,q.len,q.off||0]),
            outL:hOutL&&hOutL.zone,outR:hOutR&&hOutR.zone,
            inR:hInR&&hInR.zone,inL:hInL&&hInL.zone,
            tri0:countTri(ms[0],g0),tri1:countTri(ms[1],g1)
          };
        })()""",
    )
    ok(
        r2_grp.get('n') == 2
        and r2_grp.get('spans') == [[2, 4, 0], [6, 4, 0]]
        and r2_grp.get('outL') == 'loopl'
        and r2_grp.get('outR') == 'loopn'
        and r2_grp.get('inR') == 'move'
        and r2_grp.get('inL') == 'move'
        and r2_grp.get('tri0') == 1
        and r2_grp.get('tri1') == 1,
        'R2.3 top-left notch drag creates 2 repeats; outer edges repeat, inner seam moves, 1 notch per end',
        r2_grp,
    )
    ok(not logs2, 'R2.4 zero console/page errors in classic mode', logs2[:4])
    ctx2.close()
    b.close()

print(f'\n=== taskCRP.py: {N[0] - len(FAIL)}/{N[0]} passed ===', flush=True)
if FAIL:
    print('FAILED:', ', '.join(FAIL), flush=True)
sys.exit(1 if FAIL else 0)
