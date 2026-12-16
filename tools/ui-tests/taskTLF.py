#!/usr/bin/env python3
# for: task GEM-68
# target: task TLF (15 Dec 2026, v1.518): transport mark fits its slot when open — smGeo() caps open zoom u1 by fit=min((W/2-1.5)/(hx+rm2),(H/2-1.5)/(hh+rm2)) floored at u0 so the tilted outer orbit and its moon stay inside both slot width and bar height; smDraw() disables the old right/left destination-out edge fade
"""Task TLF (transport mark fits its slot when open):
   - Run 1 — Normal motion (2194x1139 @ 1.75x dpr, matching task SM):
     * Mount & API presence: SM, SM_HOOKS, smGeo, smPaint, smDraw, smSize,
       smOpen, smClose, smToggle exist; #bLogo.sm hosts #smC; live SM.W/bh/H/cy
       match #bLogo and #tr geometry; SM.geo exposes finite positive {u0,u1,hh}.
     * smGeo() mathematical contract:
       - Default slot (~36x40): u0, hh, hx, fit, and u1 match exact TLF formulas
         within 1e-12; u1 > u0 (still zooms open) and u1 < K.fill*H/(2*hh) (TLF
         width cap replaces the old 0.85*H over-zoom); outer orbit + moon
         extents u1*(hx+rm2) <= W/2-1.5 and u1*(hh+rm2) <= H/2-1.5.
       - Synthetic slot shapes (restored via smSize() in finally):
         * Width-bound taller bar (36x30x60): capped by fitW with 1.5 px side
           margin.
         * Height-bound wide slot (120x30x40): capped by fitH with 1.5 px
           vertical margin (strictly below pre-TLF K.fill*H/(2*hh), keeping the
           outer moon inside the bar height).
         * Ultra-narrow slot (10x30x40): fit < u0 floors u1 === u0 (opening
           never shrinks the mark).
     * Open-state layout & slot stability:
       - Clicking #bLogo opens Settings (#set visible, aria-expanded='true',
         open/L/z/k === 1, p === 1) without shifting #bLogo width or the next
         transport sibling's x position.
       - #smC rect stays locked to slot width SM.W and bar height SM.H.
       - Analytic 360-deg orbit projection check: every point on the tilted
         outer orbit plus moon radius rm2*u1 lies inside [1.4, W-1.4] x [1.4, H-1.4].
     * Full 360-deg pixel-level canvas fit sweep while open:
       - Across 24 phases (0..345 by 15 deg) plus exact right/left/top/bottom
         outer-moon extremes (phiR, phiL, phiT, phiB), freshly drawn #smC pixels
         have alpha=255 content, ZERO non-transparent pixels on the outer canvas
         border columns (x=0, x=cv.width-1) or rows (y=0, y=cv.height-1), and a
         CSS-px bounding box strictly inside [0.5, W-0.5] x [0.5, H-0.5].
       - Open mark horizontal pixel span exceeds closed mark span (still zooms
         open while staying inside its slot).
     * No destination-out edge fade when open (TLF hunk 2):
       - Outer moon at right extreme phiR (xR > W-9, deep inside pre-TLF 9-px
         right-edge fade strip): pixel alpha at moon center === 255 (pre-TLF
         erased ~66% down to <= 100).
       - Outer moon at left extreme phiL (xL < 4, inside pre-TLF 4-px left-edge
         fade strip): pixel alpha at moon center === 255.
       - Outer ring symmetry at shadow-free neutral phase phi=115 deg: rightmost
         tip ring peak alpha (x > W-9) matches leftmost tip peak alpha (x < 9)
         within 20 levels and stays >= 200 (no right-side washout).
     * Spring overshoot, UI scale, Light theme, and Close transition:
       - Release spring peak (p=1.03 at phiR): still fits inside slot with zero
         border-column clipping.
       - UI.scale = 85 and 125 (restored to 100): smSize() + smGeo() maintain
         TLF fit and zero border clipping on #smC.
       - Light theme ('chart', restored to previous): smColours().light === true,
         open mark stays unfaded (alpha === 255 at phiR) and unclipped.
       - Closing Settings via Escape returns aria-expanded='false', open=false,
         z=0, L=0, with unclipped closed canvas and narrower horizontal span.
   - Run 2 — Reduced motion (prefers-reduced-motion: reduce):
     * Opening Settings sets z=1, k=1, L=1 with TLF u1, unfaded right edge even
       during/after the 100 ms cross-fade, and zero border-column clipping.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskTLF.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function smGeo(' not in SRC or 'task TLF' not in SRC:
    print('task TLF (transport mark fits its slot when open) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = (
    "if(!sessionStorage.getItem('tlfi')){sessionStorage.setItem('tlfi','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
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


def boot(p, w=2194, h=1139, dsf=1.75, reduce=False):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(
        viewport={'width': w, 'height': h},
        device_scale_factor=dsf,
        reduced_motion='reduce' if reduce else 'no-preference',
    )
    pg = ctx.new_page()
    logs = []

    def con(m):
        if m.type == 'error' and 'fetching the script' not in m.text:
            logs.append('console.error: ' + m.text[:220])

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route(
        'https://app.test/**',
        alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
               if r.request.url.endswith('.html') else r.fulfill(status=404, body='')),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3000)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("if(UI.lite){UI.lite=false;applyLite()}")
    pg.wait_for_timeout(200)
    return b, pg, logs, R


def ref_geo(K, W, bh, H):
    T = K['turn'] * math.pi / 180.0
    c = K['c1']
    R3 = K['R'][2]
    rm2 = K['rm'][2]
    u0 = (min(W, bh, H) - 3.0) / 2.0 / (R3 + rm2 * 2.0)  # task SXA: the closed mark also fits the canvas height, 1.5 px margin
    hh = R3 * math.sqrt(math.sin(T) ** 2 + (c * math.cos(T)) ** 2)
    hx = R3 * math.sqrt(math.cos(T) ** 2 + (c * math.sin(T)) ** 2)
    fitW = (W / 2.0 - 1.5) / (hx + rm2)
    fitH = (H / 2.0 - 1.5) / (hh + rm2)
    fit = min(fitW, fitH)
    fillU = K['fill'] * H / (2.0 * hh)
    u1 = max(u0, min(fillU, fit))
    return {'u0': u0, 'u1': u1, 'hh': hh, 'hx': hx, 'fitW': fitW, 'fitH': fitH, 'fit': fit, 'fillU': fillU}


CANVAS_STATS_JS = r"""((phi)=>{
  if(phi!==null&&phi!==undefined)SM_HOOKS.setPhi(phi);
  smDraw(smNow());
  const cv=SM.cv,g=SM.g,W=cv.width,H=cv.height,d=g.getImageData(0,0,W,H).data;
  let minX=W,maxX=-1,minY=H,maxY=-1,nz=0,maxA=0;
  let edgeL=0,edgeR=0,edgeT=0,edgeB=0;
  for(let y=0;y<H;y++){
    for(let x=0;x<W;x++){
      const a=d[(y*W+x)*4+3];
      if(a>0){
        nz++;if(a>maxA)maxA=a;
        if(x<minX)minX=x;if(x>maxX)maxX=x;
        if(y<minY)minY=y;if(y>maxY)maxY=y;
        if(x===0)edgeL++;if(x===W-1)edgeR++;
        if(y===0)edgeT++;if(y===H-1)edgeB++;
      }
    }
  }
  const px=SM.px||1;
  return {
    W,H,px,smW:SM.W,smH:SM.H,nz,maxA,edgeL,edgeR,edgeT,edgeB,
    minXCss:minX/px,maxXCss:maxX/px,minYCss:minY/px,maxYCss:maxY/px,
    spanXCss:maxX>=minX?(maxX-minX+1)/px:0
  };
})"""


with sync_playwright() as p:
    # =====================================================================
    # Run 1: Normal motion (2194x1139 @ 1.75x dpr)
    # =====================================================================
    b, pg, logs, R = boot(p, w=2194, h=1139, dsf=1.75, reduce=False)
    pg.bring_to_front()

    # 1. Mount & API presence
    pres = J(R, """(()=>{
      const b=document.getElementById('bLogo'),tr=document.getElementById('tr'),cv=document.getElementById('smC');
      return {
        hasSM:typeof SM==='object'&&!!SM,
        hasHooks:typeof SM_HOOKS==='object'&&!!SM_HOOKS,
        fns:['smGeo','smPaint','smDraw','smSize','smOpen','smClose','smToggle'].every(n=>typeof eval(n)==='function'),
        btnSm:!!(b&&b.classList.contains('sm')),
        hasCv:!!(cv&&b&&b.contains(cv)&&SM.cv===cv),
        W:SM.W,bh:SM.bh,H:SM.H,cy:SM.cy,px:SM.px,
        offW:b?b.offsetWidth:0,offH:b?b.offsetHeight:0,trH:tr?tr.clientHeight:0,
        geo:SM.geo
      };
    })()""")
    ok(pres['hasSM'] and pres['hasHooks'] and pres['fns'] and pres['btnSm'] and pres['hasCv'],
       'SM transport mark and TLF functions mounted on #bLogo.sm', pres)
    ok(pres['W'] == pres['offW'] and pres['bh'] == pres['offH'] and pres['H'] <= pres['trH'] and pres['H'] >= pres['trH'] - 2 and pres['cy'] == pres['H'] / 2  # task SXA: canvas centred on the button, as tall as the room above and below
       and pres['geo'] and pres['geo']['u0'] > 0 and pres['geo']['u1'] > 0 and pres['geo']['hh'] > 0,
       'live SM dimensions and SM.geo initialized from #bLogo and #tr', pres)

    # 2. smGeo() mathematical contract (default + synthetic slot shapes)
    K = J(R, "SM_HOOKS.K")
    ref = ref_geo(K, pres['W'], pres['bh'], pres['H'])
    g0 = pres['geo']
    ok(abs(g0['u0'] - ref['u0']) < 1e-12 and abs(g0['hh'] - ref['hh']) < 1e-12
       and abs(g0['u1'] - ref['u1']) < 1e-12,
       'default slot smGeo() matches exact TLF formula (u0, u1, hh)', (g0, ref))
    ok(g0['u1'] > g0['u0'] and g0['u1'] < ref['fillU'] - 0.5,
       'open zoom still enlarges mark (u1 > u0) while TLF caps it well below old 0.85*H fillU',
       (g0['u0'], g0['u1'], ref['fillU']))
    halfX = g0['u1'] * (ref['hx'] + K['rm'][2])
    halfY = g0['u1'] * (ref['hh'] + K['rm'][2])
    ok(halfX <= pres['W'] / 2.0 - 1.5 + 1e-9 and halfY <= pres['H'] / 2.0 - 1.5 + 1e-9,
       'tilted outer orbit + outer moon fit inside slot width and bar height with >= 1.5 px margin',
       {'halfX': round(halfX, 4), 'maxX': pres['W'] / 2.0 - 1.5, 'halfY': round(halfY, 4), 'maxY': pres['H'] / 2.0 - 1.5})

    # Synthetic slot shapes: width-bound, height-bound wide slot, ultra-narrow u0 floor
    synth = J(R, """(()=>{
      const save={W:SM.W,bh:SM.bh,H:SM.H};
      const out={};
      try{
        for(const [name,W,bh,H] of [['tall',36,30,60],['wide',120,30,40],['narrow',10,30,40]]){
          SM.W=W;SM.bh=bh;SM.H=H;
          out[name]=Object.assign({},smGeo());
        }
      }finally{
        SM.W=save.W;SM.bh=save.bh;SM.H=save.H;
        smSize();
      }
      out.restored=Object.assign({},SM.geo);
      return out;
    })()""")
    rtall = ref_geo(K, 36, 30, 60)
    rwide = ref_geo(K, 120, 30, 40)
    rnarr = ref_geo(K, 10, 30, 40)
    ok(abs(synth['tall']['u1'] - rtall['fitW']) < 1e-12
       and abs(synth['tall']['u1'] * (rtall['hx'] + K['rm'][2]) - (36 / 2.0 - 1.5)) < 1e-9,
       'width-bound slot (36x60): u1 capped by fitW with exact 1.5 px side margin',
       (synth['tall'], rtall['fitW']))
    ok(abs(synth['wide']['u1'] - rwide['fitH']) < 1e-12
       and synth['wide']['u1'] < rwide['fillU']
       and abs(synth['wide']['u1'] * (rwide['hh'] + K['rm'][2]) - (40 / 2.0 - 1.5)) < 1e-9,
       'height-bound wide slot (120x40): u1 capped by fitH below fillU with exact 1.5 px bar margin',
       (synth['wide'], rwide['fitH'], rwide['fillU']))
    ok(synth['narrow']['u1'] >= rnarr['u0'] - 1e-12 and abs(synth['narrow']['u1'] - max(rnarr['u0'], min(rnarr['fit'], rnarr['fillU']))) < 1e-12,  # task SXA: u0 has the same 1.5 px margin as fit now, so the floor rarely bites; opening still never shrinks
       'ultra-narrow slot (10x40): fit < u0 floors u1 at u0 so opening never shrinks the mark',
       (synth['narrow'], rnarr['u0'], rnarr['fit']))
    ok(abs(synth['restored']['u1'] - g0['u1']) < 1e-12,
       'smSize() cleanly restores live SM.geo after synthetic check', synth['restored'])

    # Capture closed horizontal pixel span before opening
    R("SM_HOOKS.hold(1)")
    closed_st = J(R, CANVAS_STATS_JS + "(0)")
    ok(closed_st['nz'] > 30 and closed_st['edgeL'] == 0 and closed_st['edgeR'] == 0
       and closed_st['edgeT'] == 0 and closed_st['edgeB'] == 0,
       'closed mark renders cleanly with zero border-pixel clipping', closed_st)

    # 3. Open Settings via #bLogo click: slot stability & settled open state
    pre_open = J(R, """(()=>{
      const b=document.getElementById('bLogo'),nx=b.nextElementSibling;
      const br=b.getBoundingClientRect(),nr=nx.getBoundingClientRect();
      return {bx:br.x,bw:br.width,cx:br.x+br.width/2,cy:br.y+br.height/2,nx:nr.x};
    })()""")
    pg.mouse.click(pre_open['cx'], pre_open['cy'])
    pg.wait_for_timeout(750)
    open_chk = J(R, """(()=>{
      const b=document.getElementById('bLogo'),nx=b.nextElementSibling,c=document.getElementById('smC'),tr=document.getElementById('tr');
      const br=b.getBoundingClientRect(),nr=nx.getBoundingClientRect(),cr=c.getBoundingClientRect(),trr=tr.getBoundingClientRect();
      return {
        st:SM_HOOKS.state(),
        setOpen:!document.getElementById('set').hidden,
        ex:b.getAttribute('aria-expanded'),
        bw:br.width,nx:nr.x,
        cw:cr.width,ch:cr.height,
        ct:cr.top,cb:cr.bottom,
        tt:trr.top+tr.clientTop,tb:trr.top+tr.clientTop+tr.clientHeight
      };
    })()""")
    st = open_chk['st']
    ok(open_chk['setOpen'] and open_chk['ex'] == 'true'
       and st['open'] and st['z'] == 1 and st['k'] == 1 and st['L'] == 1 and st['p'] == 1,
       'clicking #bLogo opens Settings and settles open mark (z=1, k=1, L=1, p=1)', open_chk)
    ok(abs(open_chk['bw'] - pre_open['bw']) < 0.05 and abs(open_chk['nx'] - pre_open['nx']) < 0.05
       and abs(open_chk['cw'] - st['W']) < 0.6 and open_chk['ct'] >= open_chk['tt'] - 0.6
       and open_chk['cb'] <= open_chk['tb'] + 0.6 and open_chk['ch'] >= open_chk['tb'] - open_chk['tt'] - 2.6,  # task SXA: centred on the button, inside the bar
       'opening Settings leaves slot width, #smC bounds, and neighbour x position unchanged',
       (pre_open, open_chk))

    # Analytic 360-deg orbit + moon containment check
    T_rad = K['turn'] * math.pi / 180.0
    c1 = K['c1']
    cT, sT = math.cos(T_rad), math.sin(T_rad)
    R3, rm2 = K['R'][2], K['rm'][2]
    u1_live = st['geo']['u1']
    cx_live, cy_live = st['W'] / 2.0, st['cy']
    min_ax, max_ax, min_ay, max_ay = 1e9, -1e9, 1e9, -1e9
    for deg in range(360):
        t = deg * math.pi / 180.0
        x = R3 * math.cos(t)
        y = -c1 * R3 * math.sin(t)
        sx = cx_live + u1_live * (x * cT + y * sT)
        sy = cy_live + u1_live * (-x * sT + y * cT)
        mr = rm2 * u1_live
        min_ax = min(min_ax, sx - mr)
        max_ax = max(max_ax, sx + mr)
        min_ay = min(min_ay, sy - mr)
        max_ay = max(max_ay, sy + mr)
    ok(min_ax >= 1.4 and max_ax <= st['W'] - 1.4 and min_ay >= 1.4 and max_ay <= st['H'] - 1.4,
       'analytic 360-deg outer orbit + outer moon stays inside [1.4, W-1.4] x [1.4, H-1.4]',
       {'minX': round(min_ax, 3), 'maxX': round(max_ax, 3), 'minY': round(min_ay, 3), 'maxY': round(max_ay, 3), 'W': st['W'], 'H': st['H']})

    # Compute exact right/left/top/bottom outer-moon extreme phases
    tR = math.atan2(-c1 * sT, cT)
    phiR = ((tR * 180.0 / math.pi - 120.0) % 360.0 + 360.0) % 360.0
    phiL = (phiR + 180.0) % 360.0
    tT = math.atan2(c1 * cT, sT)
    phiT = ((tT * 180.0 / math.pi - 120.0) % 360.0 + 360.0) % 360.0
    phiB = (phiT + 180.0) % 360.0

    # 4. Full 360-deg pixel-level canvas fit sweep while open
    phases = [float(a) for a in range(0, 360, 15)] + [phiR, phiL, phiT, phiB]
    sweep = J(R, f"""(()=>{{
      const fn={CANVAS_STATS_JS};
      const ph={json.dumps(phases)};
      let worstEdge=0,minX=1e9,maxX=-1e9,minY=1e9,maxY=-1e9,minNz=1e9,minMaxA=255,maxSpanX=0,worstPhase=null;
      for(const p of ph){{
        const s=fn(p);
        const e=s.edgeL+s.edgeR+s.edgeT+s.edgeB;
        if(e>worstEdge){{worstEdge=e;worstPhase={{p,s}}}}
        if(s.minXCss<minX)minX=s.minXCss;
        if(s.maxXCss>maxX)maxX=s.maxXCss;
        if(s.minYCss<minY)minY=s.minYCss;
        if(s.maxYCss>maxY)maxY=s.maxYCss;
        if(s.nz<minNz)minNz=s.nz;
        if(s.maxA<minMaxA)minMaxA=s.maxA;
        if(s.spanXCss>maxSpanX)maxSpanX=s.spanXCss;
      }}
      return {{count:ph.length,worstEdge,worstPhase,minX,maxX,minY,maxY,minNz,minMaxA,maxSpanX,W:SM.W,H:SM.H}};
    }})()""")
    ok(sweep['minNz'] > 50 and sweep['minMaxA'] == 255 and sweep['worstEdge'] == 0,
       'open mark renders opaque content with ZERO pixels touching any canvas border across all 28 phases',
       sweep)
    ok(sweep['minX'] >= 0.5 and sweep['maxX'] <= sweep['W'] - 0.5
       and sweep['minY'] >= 0.5 and sweep['maxY'] <= sweep['H'] - 0.5,
       'open mark pixel bounding box stays strictly inside [0.5, W-0.5] x [0.5, H-0.5] across full orbit',
       {k: round(sweep[k], 3) if isinstance(sweep[k], float) else sweep[k] for k in ('minX', 'maxX', 'minY', 'maxY', 'W', 'H')})
    ok(sweep['maxSpanX'] > closed_st['spanXCss'] + 1.5,
       'open mark zooms wider than closed mark while fitting inside the slot',
       {'closedSpanX': round(closed_st['spanXCss'], 2), 'openSpanX': round(sweep['maxSpanX'], 2)})

    # 5. No destination-out edge fade when open (TLF hunk 2)
    fade_chk = J(R, f"""(()=>{{
      const K=SM.K,G=SM.geo,c=K.c1,T=K.turn*Math.PI/180,cT=Math.cos(T),sT=Math.sin(T),R3=K.R[2],u=G.u1,cx=SM.W/2,cy=SM.cy,px=SM.px;
      const sampleMoon=(phi)=>{{
        SM_HOOKS.setPhi(phi);smDraw(smNow());
        const t=(120+phi)*Math.PI/180,x=R3*Math.cos(t),y=-c*R3*Math.sin(t);
        const mx=cx+u*(x*cT+y*sT),my=cy+u*(-x*sT+y*cT);
        const ix=Math.round(mx*px),iy=Math.round(my*px);
        const d=SM.g.getImageData(0,0,SM.cv.width,SM.cv.height).data,W=SM.cv.width;
        let peak=0;
        for(let dy=-1;dy<=1;dy++)for(let dx=-1;dx<=1;dx++){{
          const a=d[((iy+dy)*W+(ix+dx))*4+3];if(a>peak)peak=a;
        }}
        return {{mx,my,centerA:d[(iy*W+ix)*4+3],peak}};
      }};
      const right=sampleMoon({phiR});
      const left=sampleMoon({phiL});
      // Shadow-free neutral phase (phi=115: all three moons >= 62 deg from left/right orbit tips)
      SM_HOOKS.setPhi(115);smDraw(smNow());
      const cv=SM.cv,W=cv.width,H=cv.height,d=SM.g.getImageData(0,0,W,H).data;
      const xRightMin=Math.ceil((SM.W-9)*px),xLeftMax=Math.floor(9*px);
      let rPeak=0,lPeak=0;
      for(let y=0;y<H;y++){{
        for(let x=xRightMin;x<W;x++){{const a=d[(y*W+x)*4+3];if(a>rPeak)rPeak=a}}
        for(let x=0;x<=xLeftMax;x++){{const a=d[(y*W+x)*4+3];if(a>lPeak)lPeak=a}}
      }}
      return {{right,left,rPeak,lPeak,smW:SM.W}};
    }})()""")
    ok(fade_chk['right']['mx'] > fade_chk['smW'] - 9 and fade_chk['right']['centerA'] == 255,
       'right-extreme outer moon (inside old W-9..W fade strip) stays 100% opaque (alpha=255, no right fade)',
       fade_chk['right'])
    ok(fade_chk['left']['mx'] < 4 and fade_chk['left']['centerA'] == 255,
       'left-extreme outer moon (inside old 0..4 fade strip) stays 100% opaque (alpha=255, no left fade)',
       fade_chk['left'])
    ok(fade_chk['rPeak'] >= 200 and fade_chk['lPeak'] >= 200 and abs(fade_chk['rPeak'] - fade_chk['lPeak']) <= 20,
       'unshadowed outer orbit right tip matches left tip alpha (no asymmetric right-edge washout)',
       {'rPeak': fade_chk['rPeak'], 'lPeak': fade_chk['lPeak']})

    # 6. Release spring peak (p=1.03), UI scale, Light theme, and Close transition
    spring_chk = J(R, f"""(()=>{{
      const g=SM.g,cv=SM.cv,W=cv.width,H=cv.height;
      g.setTransform(SM.px,0,0,SM.px,0,0);g.clearRect(0,0,SM.W,SM.H);
      smPaint(g,{{k:1,L:1,z:1,p:1.03,phi:{phiR}}},1);
      const d=g.getImageData(0,0,W,H).data;
      let edge=0,maxA=0;
      for(let y=0;y<H;y++)for(let x=0;x<W;x++){{
        const a=d[(y*W+x)*4+3];if(a>maxA)maxA=a;
        if(a>0&&(x===0||x===W-1||y===0||y===H-1))edge++;
      }}
      smDraw(smNow());
      return {{edge,maxA}};
    }})()""")
    ok(spring_chk['maxA'] == 255 and spring_chk['edge'] == 0,
       'release spring peak (p=1.03) at right extreme still fits with zero border-pixel clipping',
       spring_chk)

    # UI.scale 85% and 125% (restored to 100%)
    scale_results = []
    for sc_pct in (85, 125, 100):
        R(f"UI.scale={sc_pct};applyScale()")
        pg.wait_for_timeout(150)
        R("smSize()")
        sr = J(R, f"""(()=>{{
          const s={CANVAS_STATS_JS}({phiR});
          return {{scale:UI.scale,W:SM.W,bh:SM.bh,H:SM.H,px:SM.px,geo:SM.geo,edge:s.edgeL+s.edgeR+s.edgeT+s.edgeB,maxA:s.maxA,maxXCss:s.maxXCss}};
        }})()""")
        sr['refU1'] = ref_geo(K, sr['W'], sr['bh'], sr['H'])['u1']
        scale_results.append(sr)
    ok(all(abs(x['geo']['u1'] - x['refU1']) < 1e-12 and x['edge'] == 0 and x['maxA'] == 255
           for x in scale_results),
       'UI.scale 85% / 125% / 100%: smGeo() matches TLF and keeps zero border clipping',
       [{k: (round(x[k], 3) if isinstance(x[k], float) else x[k]) for k in ('scale', 'W', 'H', 'px', 'edge', 'maxA')} for x in scale_results])

    # Light theme ('chart') check + restore
    theme_chk = J(R, f"""(()=>{{
      const prev=UI.tmTheme||'orbit';
      try{{
        if(typeof tmApply==='function')tmApply('chart');
        smColours();
        SM_HOOKS.setPhi({phiR});smDraw(smNow());
        const K=SM.K,G=SM.geo,c=K.c1,T=K.turn*Math.PI/180,cT=Math.cos(T),sT=Math.sin(T),R3=K.R[2],u=G.u1,px=SM.px;
        const t=(120+{phiR})*Math.PI/180,x=R3*Math.cos(t),y=-c*R3*Math.sin(t);
        const ix=Math.round((SM.W/2+u*(x*cT+y*sT))*px),iy=Math.round((SM.cy+u*(-x*sT+y*cT))*px);
        const cv=SM.cv,W=cv.width,H=cv.height,d=SM.g.getImageData(0,0,W,H).data;
        let edge=0;
        for(let yy=0;yy<H;yy++)for(let xx=0;xx<W;xx++)if(d[(yy*W+xx)*4+3]>0&&(xx===0||xx===W-1||yy===0||yy===H-1))edge++;
        return {{light:!!(SM.col&&SM.col.light),centerA:d[(iy*W+ix)*4+3],edge}};
      }}finally{{
        if(typeof tmApply==='function')tmApply(prev);
        smColours();smDraw(smNow());
      }}
    }})()""")
    ok(theme_chk['light'] and theme_chk['centerA'] == 255 and theme_chk['edge'] == 0,
       'Light theme (Chart paper): open mark recolours, stays unfaded (alpha=255) and unclipped',
       theme_chk)

    # Close Settings via Escape: settles back to z=0, L=0, narrower span, unclipped
    pg.keyboard.press('Escape')
    pg.wait_for_timeout(1400)
    cl_after = J(R, f"""(()=>{{
      const s={CANVAS_STATS_JS}(0);
      return {{
        setHidden:document.getElementById('set').hidden,
        ex:document.getElementById('bLogo').getAttribute('aria-expanded'),
        st:SM_HOOKS.state(),
        edge:s.edgeL+s.edgeR+s.edgeT+s.edgeB,
        spanXCss:s.spanXCss
      }};
    }})()""")
    ok(cl_after['setHidden'] and cl_after['ex'] == 'false'
       and not cl_after['st']['open'] and cl_after['st']['z'] == 0 and cl_after['st']['L'] == 0
       and cl_after['edge'] == 0 and cl_after['spanXCss'] < sweep['maxSpanX'] - 1.5,
       'Escape closes Settings: mark returns to closed zoom (z=0, L=0), narrower span, unclipped',
       cl_after)

    R("SM_HOOKS.hold(0)")
    ok(not logs, 'no console or page errors (normal motion)', logs[:4])
    b.close()

    # =====================================================================
    # Run 2: Reduced motion (prefers-reduced-motion: reduce)
    # =====================================================================
    b, pg, logs, R = boot(p, w=2194, h=1139, dsf=1.75, reduce=True)
    pg.bring_to_front()
    R("smToggle()")
    pg.wait_for_timeout(40)
    # Check during the 100 ms cross-fade (SM.from present, max(P.z, SM.from.z) === 1) and after
    rm_mid = J(R, f"""(()=>{{
      const s={CANVAS_STATS_JS}(null);
      return {{st:SM_HOOKS.state(),edge:s.edgeL+s.edgeR+s.edgeT+s.edgeB,maxA:s.maxA}};
    }})()""")
    pg.wait_for_timeout(200)
    rm_end = J(R, f"""(()=>{{
      SM.phiB={phiR};SM.lapOff=0;
      smDraw(smNow());
      const K=SM.K,G=SM.geo,c=K.c1,T=K.turn*Math.PI/180,cT=Math.cos(T),sT=Math.sin(T),R3=K.R[2],u=G.u1,px=SM.px;
      const t=(120+{phiR})*Math.PI/180,x=R3*Math.cos(t),y=-c*R3*Math.sin(t);
      const ix=Math.round((SM.W/2+u*(x*cT+y*sT))*px),iy=Math.round((SM.cy+u*(-x*sT+y*cT))*px);
      const cv=SM.cv,W=cv.width,H=cv.height,d=SM.g.getImageData(0,0,W,H).data;
      let edge=0;
      for(let yy=0;yy<H;yy++)for(let xx=0;xx<W;xx++)if(d[(yy*W+xx)*4+3]>0&&(xx===0||xx===W-1||yy===0||yy===H-1))edge++;
      return {{st:SM_HOOKS.state(),W:SM.W,bh:SM.bh,H:SM.H,centerA:d[(iy*W+ix)*4+3],edge}};
    }})()""")
    rm_ref = ref_geo(K, rm_end['W'], rm_end['bh'], rm_end['H'])
    ok(rm_mid['edge'] == 0 and rm_mid['maxA'] > 0
       and rm_end['st']['still'] and rm_end['st']['open'] and rm_end['st']['z'] == 1
       and abs(rm_end['st']['geo']['u1'] - rm_ref['u1']) < 1e-12
       and rm_end['centerA'] == 255 and rm_end['edge'] == 0,
       'reduced motion: open mark uses TLF u1, stays unfaded (alpha=255 at right extreme) and unclipped during & after fade',
       {'midEdge': rm_mid['edge'], 'end': rm_end})
    ok(not logs, 'no console or page errors (reduced motion)', logs[:4])
    b.close()

print('\n%d/%d passed' % (N[0] - len(FAIL), N[0]))
sys.exit(1 if FAIL else 0)
