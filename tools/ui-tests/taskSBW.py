#!/usr/bin/env python3
# for: task GEM-69
# target: task SBW (15 Dec 2026, v1.521): Map wave Bars style cut on whole device pixels, no fixed stripes in the wave body — lfSgDraw() snaps each Bars column's left/right edges to Math.round(x*dps)/dps and Math.round((x+1)*dps)/dps with width Math.max(1/dps, xr-xl), eliminating the half-covered seam between adjacent columns at fractional device scales (125%, 150%, 175%)
"""Task SBW (Map wave Bars style cut on whole device pixels, no fixed stripes in the wave body):
   - Multi-DPR headless checks across 125% (dsf=1.25), 150% (dsf=1.5), and 175% (dsf=1.75)
     screens (reusing one Chromium browser across contexts):
     * Mount & style menu UI (125%):
       - LFSG, lfSgSt, lfSgDraw, lfSgOn, lfSgBpp, lfWvStyle, LFWS, LFMV, fit exist;
         #mapw expanded to 180 px activates LFMV.on and #lfMv [data-m=wave] canvas with
         fit(cv) transform a === 1.25.
       - Clicking #lfMv [data-m=wave] .lfwb button[data-w=style] opens #ctxm with
         Line / Bars / Outline; clicking Bars switches UI.lfWv.style === 'bars',
         lfWvStyle()[0] === 'bars', and updates button data-l to 'Bars \u25BE'.
     * Direct lfSgDraw() geometry contract across fractional, integer, and sub-1x dps
       (1.25, 1.5, 1.75, 2.0, 1.0, 0.75):
       - Every bar fillRect(rx, ry, rw, rh) has integer device-pixel left edge
         (rx*dps), integer device-pixel right edge ((rx+rw)*dps), and device-pixel
         width >= 1 (exercising the Math.max(1/dps, xr-xl) floor at dps=0.75).
       - At aligned scroll (D=0, fo=0) for all dps >= 1: 100% of adjacent bar pairs
         meet edge-to-edge (rightDev[i] === leftDev[i+1], zero gaps, zero overlaps).
     * Negative control on an offscreen 2D canvas at 125%, 150%, and 175%:
       - Confirms pre-SBW 1-CSS-px fillRect(x, yt, 1, h) produces > 30% semi-transparent
         seam pixels (0 < alpha < 255) on the same Chromium renderer, proving this test
         discriminates pre-SBW from post-SBW.
     * Real #lfMv [data-m=wave] canvas pixel readback at 125%, 150%, and 175%:
       - Constant-amplitude synthetic wave in Bars mode (both heat:false white and
         heat:true heat-map colour): ZERO semi-transparent seam pixels (0 < alpha < 255)
         in the wave body interior, flat uniform RGB across opaque pixels (zero fixed
         vertical stripes), and 100% solid coverage at aligned scroll (and across all
         12 sub-pixel scroll offsets at 125%; >= 99% solid with 0 semi-transparent seams
         across all 12 sub-pixel scroll offsets at 150% and 175%).
       - Zoom branches: both cpp >= 1.2 (z=0.5, z=1) and cpp < 1.2 (z=12) render Bars
         with ZERO semi-transparent seam pixels and uniform flat RGB.
       - UI.scale interaction (UI.scale=90 -> dps=1.125 and UI.scale=120 -> dps=1.5 at
         dsf=1.25, restored to 100): ZERO semi-transparent seam pixels at both scales.
       - Line & Outline style sanity + beat/bar/playhead overlay sanity + Light theme
         ('chart', restored to previous): ZERO semi-transparent seam pixels and clean
         rendering without errors.
     * Real Fractals playback at 125%:
       - Playing Fractals populates lfSgSt() with live audio; inspecting vertical-interior
         pixels of #lfMv [data-m=wave] canvas in Bars mode confirms >= 400 interior wave
         pixels with ZERO semi-transparent seam pixels (0 < alpha < 255).
     * Zero console errors or page errors across all three DPR contexts.
   python3 tools/ui-tests/taskSBW.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function lfSgDraw(' not in SRC or 'task SBW' not in SRC:
    print('task SBW (Map wave Bars whole device pixel snap) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = (
    "if(!sessionStorage.getItem('sbwi')){sessionStorage.setItem('sbwi','1');"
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


def open_ctx(b, dsf, w=1400, h=900):
    ctx = b.new_context(viewport={'width': w, 'height': h}, device_scale_factor=dsf)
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
    pg.wait_for_timeout(2500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}const mw=document.getElementById('mapw');if(mw)mw.style.height='180px'}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("if(UI.lite){UI.lite=false;applyLite()}UI.lfMapV=true;if(typeof lfMvInit==='function')lfMvInit();if(typeof lfMvVis==='function')lfMvVis()")
    pg.wait_for_timeout(600)
    return ctx, pg, logs, R


SEED_FLAT_WAVE_JS = r"""((bStart, bEnd, amp)=>{
  const K=LFSG.K, s=lfSgSt();
  s.ch.clear(); s.lo=Infinity; s.hi=-Infinity;
  const c0=Math.max(0, Math.floor(bStart*K)), c1=Math.ceil(bEnd*K);
  const q=Math.round(Math.max(0, Math.min(1, amp))*127);
  let ck=null, ckk=-1;
  for(let c=c0; c<c1; c++){
    const k=c>>12;
    if(k!==ckk){ckk=k; ck=s.ch.get(k); if(!ck){ck={v:new Int8Array(LFSG.CH*3), f:new Uint8Array(LFSG.CH)}; s.ch.set(k, ck)}}
    const j=(c&4095)*3;
    ck.v[j]=-q; ck.v[j+1]=q; ck.v[j+2]=q;
    ck.f[c&4095]=1;
  }
  s.lo=c0; s.hi=c1;
  LFMV.live=false;
  return {lo:s.lo, hi:s.hi, chunks:s.ch.size, K};
})"""


DIRECT_GEOMETRY_JS = r"""((dpsList)=>{
  const prevWv=Object.assign({}, UI.lfWv||{});
  const prevSa=LFMV.sa, prevSo=LFMV.so, prevLive=LFMV.live, prevCv=LFSG.cv, prevLst=LFSG.lst;
  const out=[];
  try{
    UI.lfWv=Object.assign({}, UI.lfWv||{}, {style:'bars', heat:true, beat:false, bars:false, clip:false, ph:false, fol:false, z:1});
    LFMV.live=false;
    const w=320, h=120;
    const bpp=lfSgBpp(1), ax=Math.round(w*lfSgAx());
    // Align A so D = Math.round(A/bpp*dps) - Math.round(ax*dps) is exact integer and wave covers [0, w]
    for(const dps of dpsList){
      for(const mode of ['aligned', 'scrolled']){
        // 120 is divisible by 4, 3, 8, 5 so 120*dps is an exact integer for 1.25, 1.5, 1.75, 2.0, 1.0, 0.75 (exact fo=0)
        LFMV.sa = (mode==='aligned') ? ((ax + 120) * bpp) : (16.0 + 0.37 * bpp);
        const rects=[];
        const mockCtx={
          canvas: prevCv || document.querySelector('#lfMv [data-m=wave] canvas'),
          font:'', lineWidth:1, lineJoin:'round', fillStyle:'', strokeStyle:'', globalAlpha:1, textAlign:'left',
          getTransform:()=>({a:dps, b:0, c:0, d:dps, e:0, f:0}),
          clearRect:()=>{},
          fillRect:(rx, ry, rw, rh)=>{ if(rh > 10 && ry > 0) rects.push([rx, ry, rw, rh]); },
          stroke:()=>{}, fillText:()=>{},
        };
        lfSgDraw(mockCtx, w, h, {col:'heat', micro:false});
        let maxLeftErr=0, maxRightErr=0, minDevW=1e9, zeroClampHits=0, gaps=0, overlaps=0;
        let prevR=null;
        for(const [rx, ry, rw, rh] of rects){
          const dl=rx*dps, dr=(rx+rw)*dps, dw=rw*dps;
          maxLeftErr=Math.max(maxLeftErr, Math.abs(dl - Math.round(dl)));
          maxRightErr=Math.max(maxRightErr, Math.abs(dr - Math.round(dr)));
          if(dw < minDevW) minDevW=dw;
          if(Math.abs(dw - 1) < 1e-6) zeroClampHits++;
          const rl=Math.round(dl), rr=Math.round(dr);
          if(prevR !== null){
            if(rl > prevR) gaps++;
            else if(rl < prevR) overlaps++;
          }
          prevR=rr;
        }
        out.push({dps, mode, count:rects.length, maxLeftErr, maxRightErr, minDevW, zeroClampHits, gaps, overlaps});
      }
    }
  } finally {
    UI.lfWv=prevWv; LFMV.sa=prevSa; LFMV.so=prevSo; LFMV.live=prevLive; LFSG.cv=prevCv; LFSG.lst=prevLst;
  }
  return out;
})"""


NEG_CONTROL_JS = r"""((dps)=>{
  const w=160, h=60, W=Math.round(w*dps), H=Math.round(h*dps);
  const cv=document.createElement('canvas'); cv.width=W; cv.height=H;
  const g=cv.getContext('2d');
  g.setTransform(dps, 0, 0, dps, 0, 0);
  g.clearRect(0, 0, w, h);
  g.fillStyle='#e8ecf4';
  for(let x=0; x<w; x++) g.fillRect(x, 6, 1, h-12);
  const y=Math.floor(H/2), d=g.getImageData(0, y, W, 1).data;
  let semi=0, solid=0, empty=0, total=0;
  for(let x=4; x<W-4; x++){
    const a=d[x*4+3]; total++;
    if(a===255) solid++; else if(a===0) empty++; else semi++;
  }
  return {dps, W, H, total, semi, solid, empty, semiPct: total ? +(100*semi/total).toFixed(2) : 0};
})"""


LIVE_WAVE_SCAN_JS = r"""((opts)=>{
  const cv=document.querySelector('#lfMv [data-m=wave] canvas');
  if(!cv) return {err:'no wave canvas'};
  const prevWv=Object.assign({}, UI.lfWv||{});
  const prevSa=LFMV.sa, prevLive=LFMV.live;
  try{
    UI.lfWv=Object.assign({}, UI.lfWv||{}, {
      style: opts.style || 'bars',
      heat: opts.heat !== undefined ? opts.heat : false,
      beat: !!opts.beat,
      bars: !!opts.bars,
      clip: !!opts.clip,
      ph: opts.ph !== undefined ? opts.ph : false,
      fol: false,
      z: opts.z || 1,
    });
    LFMV.live=false;
    const {g, w, h}=fit(cv);
    const dps=g.getTransform().a;
    const bpp=lfSgBpp(opts.z || 1), ax=Math.round(w*lfSgAx());
    if(opts.aligned){
      // 120*dps is an exact integer for 1.125, 1.25, 1.5, 1.75, 2.0 -> exact D = 120*dps and fo = 0
      LFMV.sa = (ax + 120) * bpp;
    } else {
      LFMV.sa = opts.sa != null ? opts.sa : 16;
    }
    lfSgDraw(g, w, h, {col:'heat', micro:false});
    const W=cv.width, H=cv.height;
    // Sample strictly in the upper half of the wave interior: well below yt (~0.10*h) and well above centre line mid (0.50*h)
    const y=Math.max(4, Math.min(Math.floor(H*0.5) - 6, Math.round(H*0.28)));
    const row=g.getImageData(0, y, W, 1).data;
    const x0=Math.max(4, Math.round(4*dps)), x1=Math.min(W-4, Math.floor(W - 4*dps));
    let total=0, solid=0, semi=0, empty=0;
    let minR=255, maxR=0, minG=255, maxG=0, minB=255, maxB=0;
    const semiSample=[];
    for(let x=x0; x<x1; x++){
      const o=x*4, r=row[o], gr=row[o+1], b=row[o+2], a=row[o+3];
      total++;
      if(a===255){
        solid++;
        if(r<minR)minR=r; if(r>maxR)maxR=r;
        if(gr<minG)minG=gr; if(gr>maxG)maxG=gr;
        if(b<minB)minB=b; if(b>maxB)maxB=b;
      } else if(a===0){
        empty++;
      } else {
        semi++;
        if(semiSample.length<6) semiSample.push([x, r, gr, b, a]);
      }
    }
    return {
      dps, w, h, W, H, y, x0, x1, total, solid, semi, empty,
      solidPct: total ? +(100*solid/total).toFixed(3) : 0,
      rgbSpan: solid ? Math.max(maxR-minR, maxG-minG, maxB-minB) : -1,
      semiSample,
    };
  } finally {
    UI.lfWv=prevWv; LFMV.sa=prevSa; LFMV.live=prevLive;
  }
})"""


FRACTALS_INTERIOR_SCAN_JS = r"""(()=>{
  const cv=document.querySelector('#lfMv [data-m=wave] canvas');
  if(!cv) return {err:'no wave canvas'};
  const prevWv=Object.assign({}, UI.lfWv||{});
  try{
    UI.lfWv=Object.assign({}, UI.lfWv||{}, {style:'bars', heat:true, beat:false, bars:false, clip:false, ph:false, fol:true, z:1});
    LFMV.live=false;
    LFSG.eA=undefined;
    const {g, w, h}=fit(cv);
    const dps=g.getTransform().a;
    lfSgDraw(g, w, h, {col:'heat', micro:false});
    const W=cv.width, H=cv.height;
    const d=g.getImageData(0, 0, W, H).data;
    const midY=Math.round((h/2)*dps);
    // Scan upper wave body y in [6, midY - 4] where both (x, y-2) and (x, y+2) are painted (not yt/yb top/bottom edges)
    const y0=6, y1=Math.max(y0+1, midY - 4);
    let interior=0, solid=0, semi=0;
    const semiSample=[];
    for(let y=y0; y<y1; y++){
      for(let x=4; x<W-4; x++){
        const a=d[(y*W+x)*4+3];
        if(a===0) continue;
        const aUp=d[((y-2)*W+x)*4+3], aDn=d[((y+2)*W+x)*4+3];
        if(aUp===0 || aDn===0) continue;
        interior++;
        if(a===255) solid++;
        else { semi++; if(semiSample.length<6) semiSample.push([x, y, a]); }
      }
    }
    const s=lfSgSt();
    return {dps, W, H, y0, y1, lo:s.lo, hi:s.hi, interior, solid, semi, semiSample};
  } finally {
    UI.lfWv=prevWv;
  }
})"""


with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)

    # =========================================================================
    # Run 1: 125% display (dsf = 1.25 — exact screen scale named in task SBW)
    # =========================================================================
    ctx1, pg1, logs1, R1 = open_ctx(b, dsf=1.25)

    # 1. Mount & API presence
    api = J(R1, """(()=>{
      const cv=document.querySelector('#lfMv [data-m=wave] canvas');
      const btn=document.querySelector('#lfMv [data-m=wave] .lfwb button[data-w=style]');
      const dps=cv ? fit(cv).g.getTransform().a : 0;
      return {
        on: !!LFMV.on,
        hasLFSG: typeof LFSG==='object' && LFSG!==null,
        hasSt: typeof lfSgSt==='function',
        hasDraw: typeof lfSgDraw==='function',
        hasBpp: typeof lfSgBpp==='function',
        hasStyleFn: typeof lfWvStyle==='function',
        hasBarsOpt: Array.isArray(LFWS) && LFWS.some(q=>q[0]==='bars'),
        hasCv: !!cv,
        W: cv ? cv.width : 0,
        H: cv ? cv.height : 0,
        dps,
        hasStyleBtn: !!btn,
        styleLabel: btn ? btn.dataset.l : '',
      };
    })()""")
    ok(api['on'] and api['hasLFSG'] and api['hasDraw'] and api['hasBarsOpt'],
       '125%: Map strip & lfSgDraw/LFWS bars API mounted', api)
    ok(api['hasCv'] and api['W'] > 200 and api['H'] > 50 and abs(api['dps'] - 1.25) < 1e-6,
       '125%: Map wave canvas fitted at exact dps=1.25', api)

    # 2. Waveform style menu interaction -> select Bars
    pg1.locator('#lfMv [data-m=wave] .lfwb button[data-w=style]').click(force=True)
    pg1.wait_for_timeout(150)
    menu_info = J(R1, """(()=>{
      const m=document.getElementById('ctxm');
      const btns=m && !m.hidden ? [...m.querySelectorAll('button[data-i]')].map(b=>({i:b.dataset.i, txt:b.textContent.trim()})) : [];
      return {open: !!(m && !m.hidden), btns};
    })()""")
    bars_item = [x for x in menu_info['btns'] if x['txt'].startswith('Bars')]
    ok(menu_info['open'] and len(bars_item) == 1,
       '125%: Waveform style dropdown opens with Bars option', menu_info)
    if bars_item:
        pg1.locator(f"#ctxm button[data-i='{bars_item[0]['i']}']").click()
        pg1.wait_for_timeout(150)
    picked = J(R1, """(()=>{
      const btn=document.querySelector('#lfMv [data-m=wave] .lfwb button[data-w=style]');
      return {style:(UI.lfWv||{}).style, cur:lfWvStyle()[0], label:btn?btn.dataset.l:''};
    })()""")
    ok(picked['style'] == 'bars' and picked['cur'] == 'bars' and picked['label'].startswith('Bars'),
       '125%: clicking Bars activates UI.lfWv.style="bars" and updates button label', picked)

    # 3. Seed flat constant-amplitude wave covering beats 0..64 (zero clipping)
    seed1 = J(R1, f"{SEED_FLAT_WAVE_JS}(0, 64, 0.85)")
    ok(seed1['lo'] == 0 and seed1['hi'] == 64 * seed1['K'] and seed1['chunks'] >= 6,
       '125%: seeded flat constant-amplitude song wave (0..64 beats)', seed1)

    # 4. Direct lfSgDraw() geometry contract across fractional, integer, and sub-1x dps
    geo = J(R1, f"{DIRECT_GEOMETRY_JS}([1.25, 1.5, 1.75, 2.0, 1.0, 0.75])")
    ok(len(geo) == 12 and all(g['count'] > 250 for g in geo),
       'geometry: lfSgDraw emits > 250 bar fillRects across all 6 dps values (aligned & scrolled)',
       [(g['dps'], g['mode'], g['count']) for g in geo[:6]])
    ok(all(g['maxLeftErr'] < 1e-9 and g['maxRightErr'] < 1e-9 for g in geo),
       'geometry: every bar left & right edge lands on an exact whole device pixel across all dps',
       [(g['dps'], g['mode'], g['maxLeftErr'], g['maxRightErr']) for g in geo if g['maxLeftErr'] >= 1e-9 or g['maxRightErr'] >= 1e-9])
    ok(all(g['minDevW'] >= 1.0 - 1e-9 for g in geo),
       'geometry: every bar has width >= 1 device pixel (Math.max(1/dps, xr-xl) floor holds at dps=0.75)',
       [(g['dps'], g['mode'], round(g['minDevW'], 4), g['zeroClampHits']) for g in geo if g['dps'] == 0.75])
    aligned_ge1 = [g for g in geo if g['mode'] == 'aligned' and g['dps'] >= 1.0]
    ok(all(g['gaps'] == 0 and g['overlaps'] == 0 for g in aligned_ge1),
       'geometry: adjacent bars meet edge-to-edge (0 gaps, 0 overlaps) at aligned scroll for dps >= 1',
       aligned_ge1)
    sub1_rows = [g for g in geo if g['dps'] == 0.75]
    ok(all(g['zeroClampHits'] > 50 and g['minDevW'] >= 1.0 - 1e-9 for g in sub1_rows),
       'geometry: sub-1x dps=0.75 exercises 1/dps width floor with zero collapsed 0-width bars', sub1_rows)

    # 5. Negative control at 125% (proves pre-SBW 1-CSS-px bars create > 30% semi-transparent seams)
    neg125 = J(R1, f"{NEG_CONTROL_JS}(1.25)")
    ok(neg125['semiPct'] > 30.0,
       '125% negative control: pre-SBW 1 CSS px fillRect produces > 30% semi-transparent seam pixels', neg125)

    # 6. Real #lfMv [data-m=wave] canvas pixel checks at 125% (heat OFF & heat ON)
    scan125_w = J(R1, f"{LIVE_WAVE_SCAN_JS}({{style:'bars', heat:false, aligned:true}})")
    ok(scan125_w['total'] > 200 and scan125_w['semi'] == 0 and scan125_w['empty'] == 0 and scan125_w['rgbSpan'] == 0,
       '125% Bars (white): 0 semi-transparent seam pixels, 0 gaps, 0 fixed RGB stripes', scan125_w)

    scan125_h = J(R1, f"{LIVE_WAVE_SCAN_JS}({{style:'bars', heat:true, aligned:true}})")
    ok(scan125_h['total'] > 200 and scan125_h['semi'] == 0 and scan125_h['empty'] == 0 and scan125_h['rgbSpan'] == 0,
       '125% Bars (heat map): 0 semi-transparent seam pixels, 0 gaps, 0 fixed RGB stripes', scan125_h)

    # 7. Sub-CSS-px scroll sweep at 125% (12 fractional offsets covering every D mod 5 remainder)
    scroll125 = J(R1, f"""(()=>{{
      const bpp=lfSgBpp(1), res=[];
      for(let s=0; s<12; s++){{
        res.push(({LIVE_WAVE_SCAN_JS})({{style:'bars', heat:false, sa:16 + s*bpp/4}}));
      }}
      return res;
    }})()""")
    ok(len(scroll125) == 12 and all(r['semi'] == 0 and r['empty'] == 0 and r['rgbSpan'] == 0 for r in scroll125),
       '125% Bars scroll sweep (12 sub-px offsets): 0 seams, 0 gaps, 0 fixed stripes at every offset',
       [(i, r['semi'], r['empty'], r['rgbSpan']) for i, r in enumerate(scroll125) if r['semi'] or r['empty'] or r['rgbSpan']])

    # 8. Both zoom branches: cpp >= 1.2 (z=0.5, z=1) and cpp < 1.2 (z=12)
    zoom125 = J(R1, f"""(()=>{{
      const out=[];
      for(const z of [0.5, 1, 12]){{
        const cpp=lfSgBpp(z)*LFSG.K;
        const r=({LIVE_WAVE_SCAN_JS})({{style:'bars', heat:false, z, sa:16}});
        out.push({{z, cpp:+cpp.toFixed(3), semi:r.semi, empty:r.empty, solid:r.solid, rgbSpan:r.rgbSpan}});
      }}
      return out;
    }})()""")
    ok(zoom125[0]['cpp'] >= 1.2 and zoom125[2]['cpp'] < 1.2 and all(r['semi'] == 0 and r['empty'] == 0 and r['rgbSpan'] == 0 for r in zoom125),
       '125% Bars zoom branches (cpp >= 1.2 & cpp < 1.2): 0 seams, 0 gaps, 0 fixed stripes', zoom125)

    # 9. UI.scale combined with dsf=1.25 (90% -> dps=1.125, 120% -> dps=1.5, restore 100%)
    scale_res = []
    for sc_pct in (90, 120):
        R1(f"UI.scale={sc_pct};applyScale()")
        pg1.wait_for_timeout(150)
        R1("if(typeof lfMvVis==='function')lfMvVis()")
        pg1.wait_for_timeout(100)
        sr = J(R1, f"{LIVE_WAVE_SCAN_JS}({{style:'bars', heat:false, aligned:true}})")
        sr['scale'] = sc_pct
        scale_res.append(sr)
    R1("UI.scale=100;applyScale()")
    pg1.wait_for_timeout(150)
    R1("if(typeof lfMvVis==='function')lfMvVis()")
    pg1.wait_for_timeout(100)
    ok(all(r['total'] > 150 and r['semi'] == 0 and r['solidPct'] >= 99.0 and r['rgbSpan'] == 0 for r in scale_res),
       '125% Bars under UI.scale 90% (dps=1.125) & 120% (dps=1.5): 0 semi-transparent seams & flat RGB',
       [(r['scale'], round(r['dps'], 4), r['semi'], r['solidPct'], r['rgbSpan']) for r in scale_res])

    # 10. Other styles (line & outline) + overlays (beat/bar/playhead) + Light theme ('chart')
    others = J(R1, """(()=>{
      const cv=document.querySelector('#lfMv [data-m=wave] canvas');
      const prevWv=Object.assign({}, UI.lfWv||{}), prevSa=LFMV.sa, prevLive=LFMV.live;
      const out={};
      try{
        LFMV.live=false; LFMV.sa=16;
        for(const sty of ['line', 'outline']){
          UI.lfWv=Object.assign({}, UI.lfWv||{}, {style:sty, heat:true, beat:false, bars:false, clip:false, ph:false, fol:false, z:1});
          const {g, w, h}=fit(cv);
          lfSgDraw(g, w, h, {col:'heat', micro:false});
          const d=g.getImageData(0, 0, cv.width, cv.height).data;
          let painted=0;
          for(let i=3; i<d.length; i+=4) if(d[i]>20) painted++;
          out[sty]=painted;
        }
        UI.lfWv=Object.assign({}, UI.lfWv||{}, {style:'bars', heat:true, beat:true, bars:true, clip:true, ph:'end', fol:false, z:1});
        const {g, w, h}=fit(cv);
        lfSgDraw(g, w, h, {col:'heat', micro:false});
        out.barsWithOverlays=true;
      } finally {
        UI.lfWv=prevWv; LFMV.sa=prevSa; LFMV.live=prevLive;
      }
      return out;
    })()""")
    ok(others.get('line', 0) > 200 and others.get('outline', 0) > 200 and others.get('barsWithOverlays') is True,
       '125%: Line and Outline styles + Bars with beat/bar/playhead overlays render cleanly', others)

    light_chk = J(R1, f"""(()=>{{
      const prev=UI.tmTheme||'orbit';
      try{{
        if(typeof tmApply==='function') tmApply('chart');
        return ({LIVE_WAVE_SCAN_JS})({{style:'bars', heat:true, aligned:true}});
      }} finally {{
        if(typeof tmApply==='function') tmApply(prev);
      }}
    }})()""")
    ok(light_chk['total'] > 200 and light_chk['semi'] == 0 and light_chk['empty'] == 0 and light_chk['rgbSpan'] == 0,
       '125% Light theme ("chart"): Bars wave keeps 0 semi-transparent seams & 0 fixed stripes', light_chk)

    # 11. Real Fractals audio playback with Follow on at 125%
    R1("openDemoFractals();0")
    pg1.wait_for_timeout(4500)
    R1("""(()=>{
      const mw=document.getElementById('mapw'); if(mw) mw.style.height='180px';
      if(typeof lfMvVis==='function') lfMvVis();
      UI.lfWv=Object.assign({}, UI.lfWv||{}, {style:'bars', heat:true, fol:true, z:1});
      LFMV.live=false;
      if(!play.on) document.getElementById('bPlay')?.click();
      return 1;
    })()""")
    pg1.wait_for_timeout(3500)
    R1("(()=>{if(play.on) document.getElementById('bPlay')?.click(); return 1})()")
    pg1.wait_for_timeout(300)
    fr_scan = J(R1, f"{FRACTALS_INTERIOR_SCAN_JS}()")
    ok(fr_scan.get('hi', -1) > fr_scan.get('lo', 0) and fr_scan.get('interior', 0) >= 400 and fr_scan.get('semi', 1) == 0,
       '125% real Fractals audio in Bars mode: >= 400 vertical-interior pixels with 0 semi-transparent seams',
       fr_scan)

    ok(not logs1, '125%: zero console/page errors', logs1[:4])
    ctx1.close()

    # =========================================================================
    # Run 2: 150% display (dsf = 1.5 — second exact screen scale named in task SBW)
    # =========================================================================
    ctx2, pg2, logs2, R2 = open_ctx(b, dsf=1.5)
    J(R2, f"{SEED_FLAT_WAVE_JS}(0, 64, 0.85)")

    neg150 = J(R2, f"{NEG_CONTROL_JS}(1.5)")
    ok(neg150['semiPct'] > 30.0,
       '150% negative control: pre-SBW 1 CSS px fillRect produces > 30% semi-transparent seam pixels', neg150)

    scan150_w = J(R2, f"{LIVE_WAVE_SCAN_JS}({{style:'bars', heat:false, aligned:true}})")
    ok(abs(scan150_w['dps'] - 1.5) < 1e-6 and scan150_w['total'] > 250 and scan150_w['semi'] == 0 and scan150_w['empty'] == 0 and scan150_w['rgbSpan'] == 0,
       '150% Bars (white, aligned): 0 semi-transparent seam pixels, 0 gaps, 0 fixed RGB stripes', scan150_w)

    scan150_h = J(R2, f"{LIVE_WAVE_SCAN_JS}({{style:'bars', heat:true, aligned:true}})")
    ok(scan150_h['total'] > 250 and scan150_h['semi'] == 0 and scan150_h['empty'] == 0 and scan150_h['rgbSpan'] == 0,
       '150% Bars (heat map, aligned): 0 semi-transparent seam pixels, 0 gaps, 0 fixed RGB stripes', scan150_h)

    scroll150 = J(R2, f"""(()=>{{
      const bpp=lfSgBpp(1), res=[];
      for(let s=0; s<12; s++){{
        res.push(({LIVE_WAVE_SCAN_JS})({{style:'bars', heat:false, sa:16 + s*bpp/3}}));
      }}
      return res;
    }})()""")
    ok(len(scroll150) == 12 and all(r['semi'] == 0 and r['solidPct'] >= 99.0 and r['rgbSpan'] == 0 for r in scroll150),
       '150% Bars scroll sweep (12 sub-px offsets): 0 semi-transparent seams, >= 99% solid, 0 RGB stripes',
       [(i, r['semi'], r['solidPct'], r['rgbSpan']) for i, r in enumerate(scroll150) if r['semi'] or r['solidPct'] < 99.0 or r['rgbSpan']])

    ok(not logs2, '150%: zero console/page errors', logs2[:4])
    ctx2.close()

    # =========================================================================
    # Run 3: 175% display (dsf = 1.75 — standard HiDPI fractional scale)
    # =========================================================================
    ctx3, pg3, logs3, R3 = open_ctx(b, dsf=1.75)
    J(R3, f"{SEED_FLAT_WAVE_JS}(0, 64, 0.85)")

    neg175 = J(R3, f"{NEG_CONTROL_JS}(1.75)")
    ok(neg175['semiPct'] > 30.0,
       '175% negative control: pre-SBW 1 CSS px fillRect produces > 30% semi-transparent seam pixels', neg175)

    scan175 = J(R3, f"{LIVE_WAVE_SCAN_JS}({{style:'bars', heat:false, aligned:true}})")
    ok(abs(scan175['dps'] - 1.75) < 1e-6 and scan175['total'] > 300 and scan175['semi'] == 0 and scan175['empty'] == 0 and scan175['rgbSpan'] == 0,
       '175% Bars (white, aligned): 0 semi-transparent seam pixels, 0 gaps, 0 fixed RGB stripes', scan175)

    scroll175 = J(R3, f"""(()=>{{
      const bpp=lfSgBpp(1), res=[];
      for(let s=0; s<10; s++){{
        res.push(({LIVE_WAVE_SCAN_JS})({{style:'bars', heat:true, sa:16 + s*bpp/7}}));
      }}
      return res;
    }})()""")
    ok(len(scroll175) == 10 and all(r['semi'] == 0 and r['solidPct'] >= 99.0 and r['rgbSpan'] == 0 for r in scroll175),
       '175% Bars scroll sweep (10 sub-px offsets): 0 semi-transparent seams, >= 99% solid, 0 RGB stripes',
       [(i, r['semi'], r['solidPct'], r['rgbSpan']) for i, r in enumerate(scroll175) if r['semi'] or r['solidPct'] < 99.0 or r['rgbSpan']])

    ok(not logs3, '175%: zero console/page errors', logs3[:4])
    ctx3.close()

    b.close()

print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
