#!/usr/bin/env python3
# for: task FT-F5
# target: task FT-F5 (snap and grid menu on the ruler with triplet steps, shared with Settings and automation)
"""Task FT-F5 (snap and grid menu): right-click the ruler (or snap.menu / snap.next commands)
   to pick the arrangement snap (auto, bar, beat, 1/2, 1/4, 1/8, triplet beat 1/3, triplet half
   beat 1/6, off) and toggle sixteenth lines; clip drags, Alt free placement, automation points
   (uvSnapB), and Settings > Editing > Snap (#st17Snap) all share the same setting.
   python3 tools/ui-tests/taskFT_F5.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
FAIL = []; N = [0]

def ok(c, m, d=''):
    N[0] += 1; print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)

FAKE = r"""(()=>{const F=window.FAKEMIDI={sent:[],asked:[],refuse:!!window.__refuseSysex,acc:null};
 const acc={inputs:new Map(),outputs:new Map(),onstatechange:null,sysexEnabled:false};F.acc=acc;
 const fire=p=>{if(acc.onstatechange)acc.onstatechange({port:p})};
 F.plug=(name,man,outName)=>{try{AudioLab.run('UI.ctlOn=Object.assign({},UI.ctlOn||{},{'+JSON.stringify(name)+':1})')}catch(e){}const id='in-'+name,oid='out-'+name;const i={id,name,manufacturer:man||'Fake',type:'input',state:'connected',onmidimessage:null};
   const o={id:oid,name:outName||name,manufacturer:man||'Fake',type:'output',state:'connected',send(d){F.sent.push({port:o.name,data:Array.from(d),t:performance.now()})}};
   acc.inputs.set(id,i);acc.outputs.set(oid,o);fire(i)};
 F.unplug=name=>{const i=acc.inputs.get('in-'+name),o=acc.outputs.get('out-'+name);if(i){i.state='disconnected';acc.inputs.delete(i.id)}if(o){o.state='disconnected';acc.outputs.delete(o.id)}fire(i)};
 F.msg=(name,b)=>{const i=acc.inputs.get('in-'+name);if(i&&i.onmidimessage)i.onmidimessage({data:new Uint8Array(b)})};
 Object.defineProperty(navigator,'requestMIDIAccess',{configurable:true,value:o=>{F.asked.push(!!(o&&o.sysex));if(o&&o.sysex&&F.refuse)return Promise.reject(new DOMException('SysEx refused','NotAllowedError'));acc.sysexEnabled=!!(o&&o.sysex);return Promise.resolve(acc)}})})()"""

INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"

def boot(p, refuse=False, dsf=1):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=dsf); pg = ctx.new_page(); logs = []
    def con(m):
        if (m.type == 'error' and 'fetching the script' not in m.text) or (m.type == 'warning' and 'nominal range' not in m.text and 'GPU stall' not in m.text and 'willReadFrequently' not in m.text):
            logs.append(m.type + ': ' + m.text[:200])
    pg.on('console', con); pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT + (';window.__refuseSysex=1;' if refuse else ';') + FAKE)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R

J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))

WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"

RULER_PT = r"""(()=>{
  const r = arr.getBoundingClientRect(), z = ZOOM || 1;
  const P = loopX();
  const yArr = TY + RUL * 0.5;
  const lo = X0 + 60, hi = X0 + arrW - 40;
  for (let xArr = lo; xArr <= hi; xArr += 24) {
    if (P && S.loopRange && xArr >= P.x1 - 14 && xArr <= P.x2 + 14) continue;
    if (typeof FB !== 'undefined' && FB && xArr >= FB.x - 10 && xArr <= FB.x + FB.w + 10) continue;
    const cx = r.left + xArr * z, cy = r.top + yArr * z;
    if (document.elementFromPoint(cx, cy) === arr) return { cx, cy, xArr, yArr };
  }
  return null;
})()"""

MENU_INFO = r"""(()=>{
  const m = document.getElementById('ctxm');
  if (!m || m.hidden) return { open: false, heads: [], items: [], lffol: false };
  const heads = [...m.querySelectorAll('.mh')].map(e => e.textContent.trim());
  const items = [...m.querySelectorAll('button[data-i]')].map(b => ({
    i: +b.dataset.i,
    label: (b.querySelector('.mlab')?.textContent || b.textContent || '').trim(),
    checked: b.getAttribute('aria-checked') === 'true',
    hasCkOn: !!b.querySelector('i.ck.on')
  }));
  return { open: true, heads, items, lffol: m.classList.contains('lffol') };
})()"""

CLIP_PT = r"""(()=>{
  const ti = S.tracks.findIndex(t => t.id === window.__f5Tid);
  if (ti < 0) return null;
  const t = S.tracks[ti], c = t.clips.find(q => q.id === window.__f5Cid);
  if (!c) return null;
  layoutRows();
  const G = clipGeom(ti, c);
  const xArr = G.x + G.w * 0.5, yArr = G.y + G.h * 0.6;
  const H = arrHit(xArr, yArr);
  const r = arr.getBoundingClientRect(), z = ZOOM || 1;
  const phx = X0 + (curDisp() - V.x) * V.ppb;
  return {
    cx: r.left + xArr * z,
    cy: r.top + yArr * z,
    start: c.start,
    ppb: V.ppb,
    z,
    zone: H.c && H.c.id === c.id ? H.zone : null,
    phDist: Math.abs(xArr - phx)
  };
})()"""

LANE_PT_FN = r"""(rawBeat => {
  const ti = S.tracks.findIndex(t => t.id === window.__f5Tid);
  if (ti < 0) return null;
  layoutRows();
  const xArr = X0 + (rawBeat - V.x) * V.ppb;
  const yArr = AY + TRY[ti] + V.th + LH * 0.5 - V.y;
  const LA = laneAt(xArr, yArr);
  const r = arr.getBoundingClientRect(), z = ZOOM || 1;
  return {
    cx: r.left + xArr * z,
    cy: r.top + yArr * z,
    hitLane: LA ? LA.k : null,
    expectedLane: 'p:' + window.__f5Aid,
    inView: yArr > AY + 4 && yArr < r.height / z - 8
  };
})"""

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # Dismiss any start screen / dialogs and normalize state
    R("(()=>{try{if(typeof wsClose==='function'&&typeof WS==='object'&&WS.on)wsClose()}catch(e){}try{closeMenu()}catch(e){}try{if(!$('#set').hidden)closeSet()}catch(e){}UI.arSnap=undefined;UI.subTicks=true;S.loopRange=null;S.loop=false;pos=0;V.x=0;V.y=0;V.ppb=96;clampV();dirty=true;return 1})()")
    pg.evaluate(WAIT_FRAME)

    # 1. Hook, commands, and stSnapA math for every step
    api = J(R, "({hook:!!(FT_HOOKS&&FT_HOOKS.snapMenu&&typeof FT_HOOKS.snapMenu.open==='function'&&typeof FT_HOOKS.snapMenu.set==='function'&&Array.isArray(FT_HOOKS.snapMenu.list)),keys:(FT_HOOKS.snapMenu.list||[]).map(o=>o[0]),cmdMenu:!!SCM.get('snap.menu'),cmdNext:!!SCM.get('snap.next')})")
    expected_keys = ['auto', 'bar', 'beat', 'half', 'quarter', 'eighth', 'third', 'sixth', 'off']
    ok(api['hook'] and api['keys'] == expected_keys, 'FT_HOOKS.snapMenu exposes open, set, and all 9 snap steps', api)
    ok(api['cmdMenu'] and api['cmdNext'], 'commands snap.menu and snap.next are registered in SCM', api)

    snap_math = J(R, """(()=>{
      const out = {};
      for (const [k, v] of [['bar',5.8],['beat',2.6],['half',1.38],['quarter',1.19],['eighth',1.18],['third',2.37],['sixth',2.18],['off',2.371]]) {
        FT_HOOKS.snapMenu.set(k);
        out[k] = stSnapA(v);
      }
      out.bad = FT_HOOKS.snapMenu.set('not-a-snap');
      out.afterBad = UI.arSnap;
      FT_HOOKS.snapMenu.set('auto');
      out.autoUnset = UI.arSnap === undefined;
      return out;
    })()""")
    ok(
        abs(snap_math['bar'] - 4) < 1e-6
        and abs(snap_math['beat'] - 3) < 1e-6
        and abs(snap_math['half'] - 1.5) < 1e-6
        and abs(snap_math['quarter'] - 1.25) < 1e-6
        and abs(snap_math['eighth'] - 1.125) < 1e-6
        and abs(snap_math['third'] - 7 / 3) < 1e-5
        and abs(snap_math['sixth'] - 13 / 6) < 1e-5
        and abs(snap_math['off'] - 2.371) < 1e-6
        and snap_math['bad'] is False
        and snap_math['afterBad'] == 'off'
        and snap_math['autoUnset'] is True,
        'stSnapA snaps accurately across all 9 steps including 1/8, 1/3, 1/6, off, and rejects invalid keys',
        snap_math
    )

    # 2. Test 1: Right-click the ruler opens the menu with the current snap ticked
    rp = J(R, RULER_PT)
    ok(rp is not None, 'found unobstructed point on the ruler', rp)
    pg.mouse.click(rp['cx'], rp['cy'], button='right')
    pg.wait_for_function("()=>!document.getElementById('ctxm').hidden", timeout=8000)
    mi = J(R, MENU_INFO)
    checked_snap = [it['label'] for it in mi['items'] if it['checked'] and it['label'] != 'Show sixteenth lines']
    six_item = [it for it in mi['items'] if it['label'] == 'Show sixteenth lines']
    ok(
        mi['open']
        and 'Snap in the arrangement' in mi['heads']
        and 'Grid lines' in mi['heads']
        and len(mi['items']) == 10
        and checked_snap == ['Automatic: follows the zoom']
        and len(six_item) == 1 and six_item[0]['checked'] and six_item[0]['hasCkOn'],
        'right-clicking the ruler opens the Snap and grid menu with Automatic and Show sixteenth lines ticked',
        [mi['heads'], checked_snap, six_item]
    )

    # 3. Test 2: Pick "Triplet beat (1/3)", drag a clip -> lands on thirds of a beat
    pg.locator('#ctxm button[data-i]', has_text='Triplet beat (1/3)').click()
    pg.wait_for_function("()=>document.getElementById('ctxm').hidden", timeout=5000)
    ok(R("UI.arSnap") == 'third', 'picking Triplet beat (1/3) sets UI.arSnap = "third"', R("UI.arSnap"))

    # Set up a clean clip on an editable instrument track at beat 4, length 4
    setup = J(R, """(()=>{
      const ti = S.tracks.findIndex(t => t.kind === 'inst' && !t.frz && !HIDT.has(t));
      const t = S.tracks[ti >= 0 ? ti : 0];
      t.frz = false;
      t.clips = [];
      const c = mkClip({start: 4, len: 4, name: 'SnapTest', notes: [{p: 60, s: 0, l: 1, v: 0.8}]});
      // for: task API (7 Dec): notes start at 's' (was 'b': undefined start, the loudness map's render met NaN)
      t.clips.push(c);
      const aid = 't:' + t.id + ':vol';
      S.pauto = S.pauto || {};
      S.pauto[aid] = [];
      t.lanes = ['p:' + aid];
      window.__f5Tid = t.id;
      window.__f5Cid = c.id;
      window.__f5Aid = aid;
      pos = 0; V.x = 0; V.ppb = 96;
      layoutRows();
      const idx = S.tracks.indexOf(t);
      V.y = Math.max(0, TRY[idx] - 12);
      clampV(); layoutRows(); dirty = true;
      return { tid: t.id, cid: c.id, aid, idx, start: c.start };
    })()""")
    pg.evaluate(WAIT_FRAME)

    cp = J(R, CLIP_PT)
    ok(cp is not None and cp['zone'] == 'move' and cp['phDist'] > 30, 'test clip is ready in move zone away from playhead', cp)
    # Drag right by +1.38 beats -> 4 + 1.38 = 5.38 -> snaps to 16/3 = 5.3333...
    dx_third = round(1.38 * cp['ppb'] * cp['z'])
    pg.mouse.move(cp['cx'], cp['cy'])
    pg.mouse.down()
    pg.mouse.move(cp['cx'] + dx_third, cp['cy'], steps=6)
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    s_third = R("findClip(window.__f5Cid).c.start")
    ok(abs(s_third - 16 / 3) < 1e-4, 'dragging clip with Triplet beat snaps start to 16/3 (5.3333)', s_third)

    # Holding Alt during a drag places freely without snapping (press Alt AFTER pointerdown so Alt-click does not split)
    cp2 = J(R, CLIP_PT)
    dx_alt = round(0.50 * cp2['ppb'] * cp2['z'])
    pg.mouse.move(cp2['cx'], cp2['cy'])
    pg.mouse.down()
    pg.keyboard.down('Alt')
    pg.mouse.move(cp2['cx'] + dx_alt, cp2['cy'], steps=6)
    pg.mouse.up()
    pg.keyboard.up('Alt')
    pg.evaluate(WAIT_FRAME)
    s_alt = R("findClip(window.__f5Cid).c.start")
    dist_third_alt = abs(s_alt - round(s_alt * 3) / 3)
    ok(abs(s_alt - (16 / 3 + 0.50)) < 0.04 and dist_third_alt > 0.10,
       'holding Alt while dragging bypasses Triplet beat snap and places freely', [s_alt, dist_third_alt])

    # 4. Test 3: Draw an automation point -> snaps to the same step (Triplet beat)
    lp = J(R, LANE_PT_FN + "(2.37)")
    ok(lp is not None and lp['hitLane'] == lp['expectedLane'] and lp['inView'],
       'automation lane is visible and hit-tested cleanly', lp)
    pg.mouse.click(lp['cx'], lp['cy'])
    pg.evaluate(WAIT_FRAME)
    pts1 = J(R, "S.pauto[window.__f5Aid].map(q=>+q.b.toFixed(5))")
    ok(len(pts1) == 1 and abs(pts1[0] - 7 / 3) < 1e-4,
       'clicking automation lane with Triplet beat snaps the new point to 7/3 (2.3333)', pts1)

    uv_chk = J(R, """(()=>{
      const free = uvSnapB(2.37, {metaKey: true, ctrlKey: true});
      const snapped = uvSnapB(2.37, {metaKey: false, ctrlKey: false});
      return { free, snapped };
    })()""")
    ok(abs(uv_chk['free'] - 2.37) < 1e-6 and abs(uv_chk['snapped'] - 7 / 3) < 1e-5,
       'uvSnapB follows UI.arSnap and respects the free-placement modifier', uv_chk)

    # 5. Test 4: Open Settings, Editing -> Snap row shows the choice and stays in sync both ways
    R("openSettings('editing')")
    pg.wait_for_selector('#st17Snap', state='visible', timeout=8000)
    st_info = J(R, """(()=>{
      const s = document.getElementById('st17Snap');
      return { val: s ? s.value : null, opts: s ? [...s.options].map(o => o.value) : [] };
    })()""")
    ok(st_info['val'] == 'third' and st_info['opts'] == expected_keys,
       'Settings > Editing > Snap row shows "third" and lists all 9 snap options', st_info)

    pg.select_option('#st17Snap', 'sixth')
    pg.evaluate(WAIT_FRAME)
    ok(R("UI.arSnap") == 'sixth', 'changing Settings > Editing > Snap to sixth updates UI.arSnap', R("UI.arSnap"))
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    rp2 = J(R, RULER_PT)
    pg.mouse.click(rp2['cx'], rp2['cy'], button='right')
    pg.wait_for_function("()=>!document.getElementById('ctxm').hidden", timeout=8000)
    mi2 = J(R, MENU_INFO)
    checked_snap2 = [it['label'] for it in mi2['items'] if it['checked'] and it['label'] != 'Show sixteenth lines']
    ok(checked_snap2 == ['Triplet half beat (1/6)'],
       'ruler Snap menu reflects the choice made in Settings ("Triplet half beat (1/6)")', checked_snap2)

    # 6. Test 5: Pick "Off: place freely" -> clips and automation points move freely
    pg.locator('#ctxm button[data-i]', has_text='Off: place freely').click()
    pg.wait_for_function("()=>document.getElementById('ctxm').hidden", timeout=5000)
    ok(R("UI.arSnap") == 'off', 'picking Off: place freely sets UI.arSnap = "off"', R("UI.arSnap"))

    R("(()=>{const c=findClip(window.__f5Cid).c;c.start=4;dirty=true;return 1})()")
    pg.evaluate(WAIT_FRAME)
    cp3 = J(R, CLIP_PT)
    dx_off = round(0.41 * cp3['ppb'] * cp3['z'])
    pg.mouse.move(cp3['cx'], cp3['cy'])
    pg.mouse.down()
    pg.mouse.move(cp3['cx'] + dx_off, cp3['cy'], steps=6)
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    s_off = R("findClip(window.__f5Cid).c.start")
    off_not_grid = (
        abs(s_off - round(s_off * 4) / 4) > 0.05
        and abs(s_off - round(s_off * 3) / 3) > 0.05
    )
    ok(abs(s_off - 4.41) < 0.03 and off_not_grid,
       'with Snap Off, dragging a clip moves freely off the grid', s_off)

    lp2 = J(R, LANE_PT_FN + "(5.41)")
    pg.mouse.click(lp2['cx'], lp2['cy'])
    pg.evaluate(WAIT_FRAME)
    pts2 = J(R, "S.pauto[window.__f5Aid].map(q=>+q.b.toFixed(5))")
    free_pt = pts2[-1] if pts2 else -1
    free_not_grid = (
        abs(free_pt - round(free_pt * 4) / 4) > 0.05
        and abs(free_pt - round(free_pt * 3) / 3) > 0.05
    )
    ok(len(pts2) == 2 and abs(free_pt - 5.41) < 0.03 and free_not_grid,
       'with Snap Off, drawing an automation point lands freely off the grid', pts2)

    # 7. Sixteenth lines toggle + snap.menu & snap.next commands
    R("SCM.get('snap.menu').run()")
    pg.wait_for_function("()=>!document.getElementById('ctxm').hidden", timeout=5000)
    mi3 = J(R, MENU_INFO)
    ok(mi3['open'] and 'Snap in the arrangement' in mi3['heads'],
       'command snap.menu opens the Snap and grid menu', mi3['heads'])
    pg.locator('#ctxm button[data-i]', has_text='Show sixteenth lines').click()
    pg.wait_for_function("()=>document.getElementById('ctxm').hidden", timeout=5000)
    ok(R("UI.subTicks") is False, 'clicking Show sixteenth lines turns UI.subTicks off', R("UI.subTicks"))

    R("SCM.get('snap.menu').run()")
    pg.wait_for_function("()=>!document.getElementById('ctxm').hidden", timeout=5000)
    mi4 = J(R, MENU_INFO)
    six_off = [it for it in mi4['items'] if it['label'] == 'Show sixteenth lines']
    ok(len(six_off) == 1 and not six_off[0]['checked'],
       'Show sixteenth lines appears unticked after turning off', six_off)
    pg.locator('#ctxm button[data-i]', has_text='Show sixteenth lines').click()
    pg.wait_for_function("()=>document.getElementById('ctxm').hidden", timeout=5000)
    ok(R("UI.subTicks") is True, 'clicking Show sixteenth lines again turns UI.subTicks back on', R("UI.subTicks"))

    seq = J(R, """(()=>{
      FT_HOOKS.snapMenu.set('auto');
      const seen = [];
      for (let i = 0; i < 9; i++) {
        SCM.get('snap.next').run();
        seen.push(UI.arSnap || 'auto');
      }
      return seen;
    })()""")
    ok(seq == ['bar', 'beat', 'half', 'quarter', 'eighth', 'third', 'sixth', 'off', 'auto'],
       'command snap.next steps through every snap mode and wraps back to auto', seq)

    # 8. QA 1 guard: right-clicking the Follow chip on the ruler keeps followMenu instead of Snap menu
    fb_pt = J(R, """(()=>{
      if (typeof FB === 'undefined' || !FB) return null;
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      const cx = r.left + (FB.x + FB.w * 0.5) * z, cy = r.top + (FB.y + FB.h * 0.5) * z;
      return { cx, cy };
    })()""")
    if fb_pt is not None:
        pg.mouse.click(fb_pt['cx'], fb_pt['cy'], button='right')
        pg.wait_for_function("()=>!document.getElementById('ctxm').hidden", timeout=5000)
        mi_fb = J(R, MENU_INFO)
        ok(mi_fb['open'] and mi_fb['lffol'] and 'Snap in the arrangement' not in mi_fb['heads'],
           'right-clicking the ruler Follow chip still opens the Follow menu, not the Snap menu',
           [mi_fb['lffol'], mi_fb['heads']])
        R("closeMenu()")

    # Cleanup
    R("(()=>{closeMenu();try{if(!$('#set').hidden)closeSet()}catch(e){}UI.arSnap=undefined;UI.subTicks=true;dirty=true;return 1})()")
    pg.wait_for_timeout(150)
    ok(not logs, 'no console or page errors', logs[:5])
    b.close()

print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
