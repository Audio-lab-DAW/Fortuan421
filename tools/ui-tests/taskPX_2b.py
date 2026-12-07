#!/usr/bin/env python3
# for: task PX
# target: task PX 2b (the mixer's cables on their own compositor layer: body.pxcab #mixWin svg.cabs{will-change:transform})
"""Task PX 2b: the mixer's cable SVG (svg.cabs) sits on its own compositor layer via
   body.pxcab #mixWin svg.cabs{will-change:transform} so the direction dots' 30 Hz updates
   do not raster the mixer strips underneath; UI.pxCab=false + pxCabSync() restores one
   shared layer (will-change:auto) with identical cable-lane pixels; direction dots still
   move (ltCdTick), cable hover/click pop-up and underlying strip hit-testing still work,
   toggling cables off/on keeps the layer, and playback with the mixer open runs cleanly.
   python3 tools/ui-tests/taskPX_2b.py [index.html] [out dir]"""
import sys, os, json, base64
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))

CAB_STATE = r"""(()=>{
  const w = document.getElementById('mixWin');
  const sv = w && w.querySelector('svg.cabs');
  if (!sv) return null;
  const cs = getComputedStyle(sv);
  const r = sv.getBoundingClientRect();
  return {
    pxcab: document.body.classList.contains('pxcab'),
    wc: cs.willChange,
    pos: cs.position,
    pe: cs.pointerEvents,
    zi: cs.zIndex,
    rect: [r.left, r.top, r.width, r.height],
    cables: cabList().length,
    cdir: sv.querySelectorAll('.cdir').length,
    chit: sv.querySelectorAll('.chit').length,
    clab: [...sv.querySelectorAll('.clab')].map(e => e.textContent)
  };
})()"""

FIND_HIT = r"""(()=>{
  const w = document.getElementById('mixWin');
  const ms = w && w.querySelector('.mxs');
  const sv = w && w.querySelector('svg.cabs');
  if (!ms || !sv) return null;
  const mr = ms.getBoundingClientRect();
  const sr = sv.getBoundingClientRect();
  const sw = sv.width.baseVal.value || sr.width || 1;
  const sh = sv.height.baseVal.value || sr.height || 1;
  const sx = sr.width / sw, sy = sr.height / sh;
  for (const p of sv.querySelectorAll('.chit')) {
    const L = p.getTotalLength();
    if (!(L > 4)) continue;
    const m = p.getScreenCTM();
    for (const f of [0.5, 0.35, 0.65, 0.25, 0.75, 0.15, 0.85]) {
      const q = p.getPointAtLength(L * f);
      const cands = [[sr.left + q.x * sx, sr.top + q.y * sy]];
      if (m) cands.push([q.x * m.a + q.y * m.c + m.e, q.x * m.b + q.y * m.d + m.f]);
      for (const [x, y] of cands) {
        if (x <= mr.left + 4 || x >= mr.right - 4 || y <= mr.top + 4 || y >= mr.bottom - 4) continue;
        if (x <= 2 || x >= innerWidth - 2 || y <= 2 || y >= innerHeight - 2) continue;
        const el = document.elementFromPoint(x, y);
        if (el === p || (el && el.closest && el.closest('.chit') === p)) {
          const i = +p.dataset.i, c = CAB.list[i];
          return { x, y, i, a: c ? c.a.name : '', b: c ? c.b.name : '' };
        }
      }
    }
  }
  return null;
})()"""

LANE_CLIP = r"""(()=>{
  const w = document.getElementById('mixWin');
  const ms = w && w.querySelector('.mxs');
  if (!ms || !CAB.G) return null;
  const mr = ms.getBoundingClientRect();
  const sy = (CAB.G.sy2 != null ? CAB.G.sy2 : CAB.G.sy) * (CAB.G.k || 1);
  const x = Math.max(0, Math.floor(mr.left));
  const y = Math.max(0, Math.floor(mr.top + sy - 2));
  const rw = Math.floor(Math.min(innerWidth, mr.right) - x);
  const rh = Math.floor(Math.min(innerHeight, mr.bottom) - y);
  return (rw > 20 && rh > 12) ? { x, y, width: rw, height: rh } : null;
})()"""

STRIP_HIT = r"""(()=>{
  const w = document.getElementById('mixWin');
  const ms = w && w.querySelector('.mxs');
  if (!ms) return null;
  const mr = ms.getBoundingClientRect();
  for (const mx of ms.querySelectorAll('.mx[data-id]')) {
    const r = mx.getBoundingClientRect();
    const x = r.left + r.width * 0.5, y = r.top + Math.min(28, r.height * 0.2);
    if (x <= mr.left + 4 || x >= mr.right - 4 || y <= mr.top + 4 || y >= mr.bottom - 4) continue;
    const el = document.elementFromPoint(x, y);
    return {
      id: mx.dataset.id,
      hitInStrip: !!(el && el.closest && el.closest('.mx[data-id]') === mx),
      hitInCabs: !!(el && el.closest && el.closest('svg.cabs')),
      tag: el ? el.tagName : null
    };
  }
  return null;
})()"""

COMPARE_PNGS = r"""async ([u1, u2]) => {
  const load = u => new Promise((res, rej) => {
    const im = new Image();
    im.onload = () => res(im);
    im.onerror = () => rej(new Error('png decode failed'));
    im.src = 'data:image/png;base64,' + u;
  });
  const [a, b] = await Promise.all([load(u1), load(u2)]);
  if (a.width !== b.width || a.height !== b.height) return { ok: false, size: [[a.width, a.height], [b.width, b.height]] };
  const c = document.createElement('canvas'); c.width = a.width; c.height = a.height;
  const g = c.getContext('2d');
  g.drawImage(a, 0, 0); const d1 = g.getImageData(0, 0, c.width, c.height).data;
  g.clearRect(0, 0, c.width, c.height);
  g.drawImage(b, 0, 0); const d2 = g.getImageData(0, 0, c.width, c.height).data;
  const n = a.width * a.height; let tot = 0, diff = 0;
  for (let i = 0; i < d1.length; i += 4) {
    const dr = Math.abs(d1[i] - d2[i]), dg = Math.abs(d1[i + 1] - d2[i + 1]), db = Math.abs(d1[i + 2] - d2[i + 2]);
    tot += dr + dg + db;
    if (Math.max(dr, dg, db) > 8) diff++;
  }
  const mean = tot / (n * 3 || 1), frac = diff / (n || 1);
  return { ok: mean < 1.0 && frac < 0.005, mean: +mean.toFixed(4), diff_px: diff, total_px: n, frac: +frac.toFixed(5) };
}"""

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # 1. API, default body.pxcab class, and style rule
    R("(()=>{UI.glassChecked=1;return 1})()")
    ok(R("typeof pxCabSync==='function'"), 'pxCabSync is defined')
    ok(R("document.body.classList.contains('pxcab')"), 'body.pxcab is on by default')
    ok(R("[...document.querySelectorAll('style')].some(s=>s.textContent.includes('body.pxcab #mixWin svg.cabs{will-change:transform}'))"),
       'body.pxcab #mixWin svg.cabs{will-change:transform} rule is installed')

    # 2. Switch UI.pxCab + pxCabSync()
    ok(R("(()=>{UI.pxCab=false;pxCabSync();return !document.body.classList.contains('pxcab')})()"),
       'UI.pxCab=false + pxCabSync() removes body.pxcab')
    ok(R("(()=>{UI.pxCab=undefined;pxCabSync();return document.body.classList.contains('pxcab')})()"),
       'restoring UI.pxCab + pxCabSync() restores body.pxcab')

    # 3. Open mixer with cables shown
    R("(()=>{const w=document.getElementById('mixWin');if(!w||w.hidden)openMixer();mxsSet('cab',1);cabDraw();return 1})()")
    pg.wait_for_function("()=>AudioLab.run('(()=>{const w=document.getElementById(\"mixWin\"),sv=w&&!w.hidden&&w.querySelector(\"svg.cabs\");return !!(sv&&sv.querySelectorAll(\".cdir\").length>0&&sv.querySelectorAll(\".chit\").length>0)})()')", timeout=10000)
    st_on = J(R, CAB_STATE)
    ok(st_on and st_on['cables'] >= 1 and st_on['cdir'] >= 1 and st_on['chit'] >= 1 and st_on['rect'][2] > 50 and st_on['rect'][3] > 50,
       'mixer opens with cables, direction dots, and hit paths drawn', st_on)

    # 4. Computed styles and geometry: PX 2b on vs UI.pxCab=false
    ok(st_on['pxcab'] and st_on['wc'] == 'transform' and st_on['pos'] == 'absolute' and st_on['pe'] == 'none' and st_on['zi'] == '6',
       'PX 2b on: #mixWin svg.cabs has will-change:transform, absolute, pointer-events:none, z-index:6', st_on)

    R("(()=>{UI.pxCab=false;pxCabSync();return 1})()")
    st_off = J(R, CAB_STATE)
    ok(st_off and not st_off['pxcab'] and st_off['wc'] == 'auto',
       'UI.pxCab=false: #mixWin svg.cabs reverts to will-change:auto', st_off)
    geo_same = all(abs(st_on['rect'][i] - st_off['rect'][i]) < 0.5 for i in range(4))
    ok(geo_same and st_on['cables'] == st_off['cables'] and st_on['clab'] == st_off['clab'],
       'geometry, cable count, and labels are unchanged between PX 2b on and off', [st_on['rect'], st_off['rect'], len(st_on['clab'])])

    R("(()=>{UI.pxCab=undefined;pxCabSync();return 1})()")
    st_back = J(R, CAB_STATE)
    ok(st_back and st_back['pxcab'] and st_back['wc'] == 'transform',
       'restoring UI.pxCab restores will-change:transform on #mixWin svg.cabs', st_back)

    # 5. Same cable-lane pixels with PX 2b on vs off (dots frozen briefly for deterministic capture)
    clip = J(R, LANE_CLIP)
    ok(clip is not None, 'computed cable-lane clip rect', clip)
    if clip is not None:
        R("(()=>{const sv=document.querySelector('#mixWin svg.cabs');sv.classList.add('cstill');for(const e of sv.querySelectorAll('.cdir'))e.style.strokeDashoffset='0';return 1})()")
        pg.wait_for_timeout(2500)  # API 7 Dec: the frozen dots land after 120 ms on slow runners (on vs on differed too)
        png_on = pg.screenshot(clip=clip)
        R("(()=>{UI.pxCab=false;pxCabSync();return 1})()")
        pg.wait_for_timeout(2500)
        png_off = pg.screenshot(clip=clip)
        R("(()=>{UI.pxCab=undefined;pxCabSync();const sv=document.querySelector('#mixWin svg.cabs');if(sv){sv.classList.remove('cstill');sv._ltCd='';for(const e of sv.querySelectorAll('.cdir'))e.style.strokeDashoffset=''}return 1})()")
        px_info = pg.evaluate(COMPARE_PNGS, [base64.b64encode(png_on).decode('ascii'), base64.b64encode(png_off).decode('ascii')])
        ok(px_info and px_info['ok'], 'cable-lane pixels match between PX 2b on and off', px_info)

    # 6. Direction dots keep moving via ltCdTick on the promoted layer
    cd0 = J(R, "({ltcd:document.body.classList.contains('ltcd'),still:document.querySelector('#mixWin svg.cabs').classList.contains('cstill'),cd:LTB3.cd,off:(document.querySelector('#mixWin svg.cabs .cdir')?.style.strokeDashoffset)||''})")
    ok(cd0['ltcd'] and not cd0['still'], 'ltcd active and cables not still', cd0)
    pg.wait_for_function("c0=>AudioLab.run('LTB3.cd')>c0+1", arg=cd0['cd'], timeout=6000)
    cd1 = J(R, "({cd:LTB3.cd,off:(document.querySelector('#mixWin svg.cabs .cdir')?.style.strokeDashoffset)||''})")
    ok(cd1['cd'] > cd0['cd'] and cd1['off'] != '' and cd1['off'] != cd0['off'],
       'cable direction dots advance (ltCdTick updates strokeDashoffset)', [cd0, cd1])

    # 7. Hover, click pop-up, unhover, and pass-through to mixer strips work on the promoted layer
    hit = J(R, FIND_HIT)
    ok(hit is not None, 'found clickable cable hit path (.chit) on promoted svg.cabs', hit)
    if hit is not None:
        pg.mouse.move(hit['x'], hit['y'])
        pg.wait_for_timeout(150)
        hov = J(R, "({hov:CAB.hov,svHov:document.querySelector('#mixWin svg.cabs').classList.contains('hov'),hi:document.querySelectorAll('#mixWin svg.cabs .hi').length,cabhi:document.querySelectorAll('#mixWin .cabhi').length})")
        ok(hov['hov'] == hit['i'] and hov['svHov'] and hov['hi'] >= 1 and hov['cabhi'] >= 1,
           'hovering a cable highlights the cable and connected channels', [hit['i'], hov])

        pg.mouse.click(hit['x'], hit['y'])
        pg.wait_for_timeout(150)
        pop = J(R, "(()=>{const p=document.getElementById('cabPop');return p?{open:true,txt:p.textContent.slice(0,200)}:{open:false,txt:''}})()")
        ok(pop['open'] and hit['a'] in pop['txt'] and hit['b'] in pop['txt'],
           'clicking a cable opens #cabPop showing source and target channels', [hit['a'], hit['b'], pop])

        pg.keyboard.press('Escape')
        pg.wait_for_timeout(120)
        ok(not R("!!document.getElementById('cabPop')"), 'Escape closes #cabPop')

        pg.mouse.move(10, 10)
        pg.wait_for_timeout(150)
        unhov = J(R, "({hov:CAB.hov,svHov:document.querySelector('#mixWin svg.cabs').classList.contains('hov'),hi:document.querySelectorAll('#mixWin svg.cabs .hi').length})")
        ok(unhov['hov'] == -1 and not unhov['svHov'] and unhov['hi'] == 0,
           'moving pointer off cable clears hover highlight', unhov)

    sh = J(R, STRIP_HIT)
    ok(sh and sh['hitInStrip'] and not sh['hitInCabs'],
       'promoted svg.cabs keeps pointer-events:none so mixer strips underneath remain clickable', sh)

    # 8. Toggling cables off and back on recreates svg.cabs on its own layer
    R("mxsSet('cab',0)")
    pg.wait_for_timeout(200)
    try:  # task API (7 Dec): the mixer redraws on its next frame, which can take seconds on the slow runner
        pg.wait_for_function("()=>!AudioLab.run('!!document.querySelector(\"#mixWin svg.cabs\")')", timeout=20000)
    except Exception:
        pass
    ok(not R("!!document.querySelector('#mixWin svg.cabs')"), 'mxsSet(cab, 0) removes #mixWin svg.cabs')
    R("mxsSet('cab',1)")
    pg.wait_for_function("()=>!!AudioLab.run('document.querySelector(\"#mixWin svg.cabs .cdir\")')", timeout=8000)
    st_re = J(R, CAB_STATE)
    ok(st_re and st_re['wc'] == 'transform' and st_re['cables'] >= 1,
       'mxsSet(cab, 1) recreates #mixWin svg.cabs with will-change:transform', st_re)

    # 9. Playback with the mixer and cables open
    R("(()=>{UI.countIn=false;S.click=false;S.loop=true;pos=0;try{ensureCtx()}catch(e){}start();return 1})()")
    pg.wait_for_timeout(150)
    p0 = J(R, "({pos:curDisp(),cd:LTB3.cd})")
    pg.wait_for_timeout(600)
    # task API (7 Dec): on a slow runner 600 ms can hold less than one drawn frame; wait up to 20 s (mixer glass on SwiftShader: a frame can take seconds) for the dots' next step
    try:
        pg.wait_for_function("c=>AudioLab.run('LTB3.cd')>c", arg=p0["cd"], timeout=20000)
    except Exception:
        pass
    p1 = J(R, "({on:play.on,pos:curDisp(),cd:LTB3.cd,still:document.querySelector('#mixWin svg.cabs').classList.contains('cstill'),n:document.querySelectorAll('#mixWin svg.cabs').length,same:(document.getElementById('mixWin')._ltSv===document.querySelector('#mixWin svg.cabs')),frn:FRN,ltcd:document.body.classList.contains('ltcd'),wc:getComputedStyle(document.querySelector('#mixWin svg.cabs')).willChange})")
    ok(p1['on'] and abs(p1['pos'] - p0['pos']) > 0.05 and p1['wc'] == 'transform' and p1['cd'] > p0['cd'],
       'playback advances with cables on their own layer and dots moving', [p0, p1])

    # Cleanup
    R("(()=>{stop();cabPopClose();UI.pxCab=undefined;pxCabSync();return 1})()")
    pg.wait_for_timeout(150)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()

print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
