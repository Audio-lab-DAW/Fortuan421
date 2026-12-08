#!/usr/bin/env python3
# for: task GEM-16
# target: task OV7 (lane F, overlays: drop targets v0.446 / v0.477 / v0.488 / v0.493)
"""Task OV7 (lane F, overlays — drop targets and keyboard file placement):
   - OV7a (v0.446, #ov7): dragging Files over #arr lazily creates #ov7
     (dashed amber .ov7r row outline, 2 px amber .ov7l start line, .ov7t read-out
     'bar B · beat b · S.SS s → track “Name”' or '→ a new audio track' over MIDI
     tracks or below TOTH), clamps the read-out inside the right edge, hides on
     out-of-bounds dragover / Escape / dragleave (outside #arr) / dragend / drop,
     and real WAV drops land clips at the shown beat (existing audio track or new
     audio track). Non-file dragover is ignored.
   - OV7b (v0.477, #ov7m): dragging an audio file over open #mixWin lazily creates
     #ov7m (dashed amber outline over the Mixer window, 'Drop to set the reference
     song', updating to 'Drop to replace the reference song “<name>”' once a
     reference is loaded), rejects non-audio files, hides on Escape / dragleave
     outside / drop, and dropping a real WAV loads it as the reference (refLoad).
   - OV7 keyboard (v0.488, arr.placeAudio): command 'Place an audio file at the
     playhead…' in xtCommands() and the Command Palette (#ovPal) triggers #file
     via importTo with the selected audio track (or null -> new audio track) at the
     snapped playhead beat and places the chosen WAV there.
   - OV7c (v0.493, #ov7d): dragging a Mixer device slot (.slot[data-fid]) over a
     Mixer rack (.mxi[data-tid]) lazily creates #ov7d with a 2 px amber insertion
     line and 'Move/Copy <device> to <track>, slot <n>' label (Alt/Shift -> Copy,
     empty rack -> slot 1, own slot without modifier -> end of rack), hides outside
     .mxi / on Escape / dragleave / drop / dragend, and drop moves or copies the
     effect.
   - Motion & themes: body.lkm1 (Signal-only motion) and body.lite (Light
     performance mode) disable fade transitions on #ov7, #ov7m and #ov7d; Light
     theme keeps drop targets visible; zero console or page errors.
   python3 tools/ui-tests/taskOV7.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'task OV7, pick X1' not in SRC:
    print('OV7 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('c1i')){"
    "sessionStorage.setItem('c1i','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))"
    "}"
)
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
WAIT_FADE = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(()=>setTimeout(res,80))))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'Failed to load resource' not in m.text
        ) or (
            m.type == 'warning'
            and 'nominal range' not in m.text
            and 'GPU stall' not in m.text
            and 'willReadFrequently' not in m.text
        ):
            logs.append(m.type + ': ' + m.text[:200])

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
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R


J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))

HELPERS_JS = r"""(() => {
  window.__ov7MakeWav = function(name, freq, durSec) {
    const sr = 44100;
    const n = Math.max(4410, Math.round(sr * (durSec || 0.5)));
    const dataBytes = n * 2;
    const buf = new ArrayBuffer(44 + dataBytes);
    const dv = new DataView(buf);
    const wStr = (off, s) => { for (let i = 0; i < s.length; i++) dv.setUint8(off + i, s.charCodeAt(i)); };
    wStr(0, 'RIFF');
    dv.setUint32(4, 36 + dataBytes, true);
    wStr(8, 'WAVE');
    wStr(12, 'fmt ');
    dv.setUint32(16, 16, true);
    dv.setUint16(20, 1, true);
    dv.setUint16(22, 1, true);
    dv.setUint32(24, sr, true);
    dv.setUint32(28, sr * 2, true);
    dv.setUint16(32, 2, true);
    dv.setUint16(34, 16, true);
    wStr(36, 'data');
    dv.setUint32(40, dataBytes, true);
    const f = freq || 440;
    for (let i = 0; i < n; i++) {
      dv.setInt16(44 + i * 2, Math.round(Math.sin(2 * Math.PI * f * i / sr) * 0.25 * 32767), true);
    }
    return new File([buf], name || 'ov7-test.wav', { type: 'audio/wav' });
  };

  window.__ov7NormCol = function(v) {
    const s = document.createElement('span');
    s.style.color = v;
    s.style.display = 'none';
    document.body.appendChild(s);
    const out = getComputedStyle(s).color;
    s.remove();
    return out;
  };

  window.__ov7FileDT = function(file) {
    const dt = new DataTransfer();
    dt.items.add(file);
    return dt;
  };

  window.__ov7TextDT = function(txt) {
    const dt = new DataTransfer();
    dt.setData('text/plain', txt || 'plain');
    return dt;
  };

  window.__ov7DispatchArr = function(type, clientX, clientY, dt, extra) {
    const ev = new DragEvent(type, Object.assign({
      bubbles: true,
      cancelable: true,
      clientX: clientX,
      clientY: clientY,
      dataTransfer: dt || null,
    }, extra || {}));
    arr.dispatchEvent(ev);
    return { defaultPrevented: ev.defaultPrevented };
  };

  window.__ov7InspectArr = function() {
    const el = document.getElementById('ov7');
    const amber = window.__ov7NormCol('var(--amber, #f5a524)');
    const out = {
      exists: !!el,
      inBody: !!(el && el.parentElement === document.body),
      sameRef: !!(el && OV7.el === el),
      hasEv: !!OV7.ev,
      amber,
    };
    if (!el) return out;
    const cs = getComputedStyle(el);
    const rr = el.children[0], ln = el.children[1], tx = el.children[2];
    const rcs = rr ? getComputedStyle(rr) : null;
    const lcs = ln ? getComputedStyle(ln) : null;
    const tcs = tx ? getComputedStyle(tx) : null;
    out.el = {
      on: el.classList.contains('on'),
      childCount: el.children.length,
      position: cs.position,
      pointerEvents: cs.pointerEvents,
      zIndex: cs.zIndex,
      opacity: parseFloat(cs.opacity),
      transProp: cs.transitionProperty,
      transDur: cs.transitionDuration,
    };
    if (rr && rcs) {
      out.row = {
        cls: rr.className,
        left: parseFloat(rr.style.left),
        top: parseFloat(rr.style.top),
        width: parseFloat(rr.style.width),
        height: parseFloat(rr.style.height),
        borderStyle: rcs.borderTopStyle,
        borderColor: rcs.borderTopColor,
      };
    }
    if (ln && lcs) {
      out.line = {
        cls: ln.className,
        left: parseFloat(ln.style.left),
        top: parseFloat(ln.style.top),
        height: parseFloat(ln.style.height),
        width: parseFloat(lcs.width),
        bg: lcs.backgroundColor,
      };
    }
    if (tx && tcs) {
      out.label = {
        cls: tx.className,
        text: tx.textContent,
        left: parseFloat(tx.style.left),
        top: parseFloat(tx.style.top),
        borderColor: tcs.borderTopColor,
      };
    }
    return out;
  };

  window.__ov7InspectMix = function() {
    const el = document.getElementById('ov7m');
    const amber = window.__ov7NormCol('var(--amber, #f5a524)');
    const w = document.querySelector('#mixWin:not([hidden])');
    const wr = w ? w.getBoundingClientRect() : null;
    const z = ZOOM || 1;
    const out = {
      exists: !!el,
      inBody: !!(el && el.parentElement === document.body),
      sameRef: !!(el && OV7M.el === el),
      amber,
      mixRect: wr ? { left: wr.left / z, top: wr.top / z, width: wr.width / z, height: wr.height / z } : null,
    };
    if (!el) return out;
    const cs = getComputedStyle(el);
    const b = el.firstElementChild;
    out.el = {
      on: el.classList.contains('on'),
      position: cs.position,
      pointerEvents: cs.pointerEvents,
      zIndex: cs.zIndex,
      opacity: parseFloat(cs.opacity),
      borderStyle: cs.borderTopStyle,
      borderColor: cs.borderTopColor,
      transProp: cs.transitionProperty,
      transDur: cs.transitionDuration,
      left: parseFloat(el.style.left),
      top: parseFloat(el.style.top),
      width: parseFloat(el.style.width),
      height: parseFloat(el.style.height),
      text: b ? b.textContent : null,
    };
    return out;
  };

  window.__ov7InspectDev = function() {
    const el = document.getElementById('ov7d');
    const amber = window.__ov7NormCol('var(--amber, #f5a524)');
    const out = {
      exists: !!el,
      inBody: !!(el && el.parentElement === document.body),
      sameRef: !!(el && OV7D.el === el),
      src: OV7D.src ? { tid: OV7D.src.tid, fid: OV7D.src.fid } : null,
      key: OV7D.key,
      amber,
    };
    if (!el) return out;
    const cs = getComputedStyle(el);
    const ln = el.firstElementChild, lb = el.lastElementChild;
    const lcs = ln ? getComputedStyle(ln) : null;
    out.el = {
      on: el.classList.contains('on'),
      position: cs.position,
      pointerEvents: cs.pointerEvents,
      zIndex: cs.zIndex,
      opacity: parseFloat(cs.opacity),
      transProp: cs.transitionProperty,
      transDur: cs.transitionDuration,
    };
    if (ln && lcs) {
      out.line = {
        left: parseFloat(ln.style.left),
        top: parseFloat(ln.style.top),
        width: parseFloat(ln.style.width),
        height: parseFloat(lcs.height),
        bg: lcs.backgroundColor,
      };
    }
    if (lb) {
      out.label = {
        text: lb.textContent,
        left: parseFloat(lb.style.left),
        top: parseFloat(lb.style.top),
      };
    }
    return out;
  };
})()"""


def confirm_impq(pg):
    """Wait for the #impq import dialog, leave project tempo unchanged, and click Continue."""
    pg.wait_for_selector('#impq #impOK', timeout=10000)
    pg.evaluate(r"""() => {
      const t = document.getElementById('impT');
      if (t && t.checked) t.checked = false;
      const okb = document.getElementById('impOK');
      if (okb) okb.click();
    }""")
    pg.wait_for_function("() => !document.getElementById('impq')", timeout=10000)


with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R(HELPERS_JS)

    # Save user settings so we can restore them cleanly at the end
    R(r"""(() => {
      window.__ov7Save = {
        lkMotion: UI.lkMotion,
        pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
        liteMan: UI.liteMan,
      };
    })()""")

    # 1. Lazy creation: none of #ov7, #ov7m, #ov7d exist before their drags
    init_state = J(R, "{a: window.__ov7InspectArr(), m: window.__ov7InspectMix(), d: window.__ov7InspectDev()}")
    ok(not init_state['a']['exists'] and not init_state['m']['exists'] and not init_state['d']['exists']
       and init_state['d']['src'] is None,
       'OV7 overlays (#ov7, #ov7m, #ov7d) are lazily created and absent at boot',
       {k: init_state[k]['exists'] for k in ('a', 'm', 'd')})

    # =========================================================================
    # PART 1: OV7a — Arrangement file drop targets (#ov7, v0.446)
    # =========================================================================
    arr_setup = J(R, r"""(() => {
      let instIdx = S.tracks.findIndex(t => t.kind === 'inst');
      if (instIdx < 0) {
        const nt = mkTrack('inst', 'saw', 'OV7 Synth');
        S.tracks.unshift(nt);
        instIdx = 0;
      }
      const audioT = mkTrack('audio', null, 'OV7 Audio');
      S.tracks.splice(instIdx + 1, 0, audioT);
      V.x = 0;
      V.y = 0;
      layoutRows();
      dirty = true;
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      return {
        instIdx,
        instId: S.tracks[instIdx].id,
        audioIdx: instIdx + 1,
        audioId: audioT.id,
        audioName: audioT.name,
        trackCount: S.tracks.length,
        bpm: S.bpm,
        X0, AY, th: V.th, ppb: V.ppb, Vx: V.x, Vy: V.y,
        TRY_inst: TRY[instIdx],
        TRY_audio: TRY[instIdx + 1],
        TOTH,
        arrR: { left: r.left, top: r.top, width: r.width, height: r.height, z },
      };
    })()""")
    pg.evaluate(WAIT_FRAME)

    # 1a. Non-file dragover on #arr is ignored
    R(r"""(() => {
      const r = arr.getBoundingClientRect();
      window.__ov7DispatchArr('dragover', r.left + r.width * 0.5, r.top + r.height * 0.5, window.__ov7TextDT('hello'));
    })()""")
    pg.evaluate(WAIT_FRAME)
    non_file = J(R, "window.__ov7InspectArr()")
    ok(not non_file['exists'], 'OV7a ignores non-file dragover (text/plain) on #arr', non_file)

    # 1b. File dragover over the audio track row
    audio_drag = J(R, r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      const ai = S.tracks.findIndex(t => t.name === 'OV7 Audio');
      const targetBeat = 5;
      const x = X0 + (targetBeat - V.x) * V.ppb;
      const y = AY + TRY[ai] - V.y + V.th * 0.5;
      const cx = r.left + x * z, cy = r.top + y * z;
      const dt = window.__ov7FileDT(window.__ov7MakeWav('probe.wav', 440, 0.5));
      window.__ov7DispatchArr('dragover', cx, cy, dt);
      const b = Math.max(0, snapA(V.x + (Math.max(x, X0) - X0) / V.ppb, false));
      const P = barPos(b);
      const sec = b * 60 / S.bpm;
      const L = r.left / z, T = r.top / z, W = r.width / z, Hh = r.height / z;
      return {
        cx, cy, b,
        expText: 'bar ' + (P.bar + 1) + ' · beat ' + (Math.floor(P.inBar) + 1) + ' · ' + sec.toFixed(2) + ' s → track “OV7 Audio”',
        expRow: { left: L + X0, top: T + AY + TRY[ai] - V.y, width: Math.max(0, W - X0), height: V.th },
        expLine: { left: L + X0 + (b - V.x) * V.ppb, top: T + AY, height: Math.max(0, Hh - AY) },
      };
    })()""")
    pg.evaluate(WAIT_FADE)
    ov7_audio = J(R, "window.__ov7InspectArr()")
    ok(ov7_audio['exists'] and ov7_audio['inBody'] and ov7_audio['sameRef']
       and ov7_audio['el']['on'] and ov7_audio['el']['opacity'] > 0.99
       and ov7_audio['el']['position'] == 'fixed'
       and ov7_audio['el']['pointerEvents'] == 'none'
       and ov7_audio['el']['zIndex'] == '9000'
       and ov7_audio['el']['childCount'] == 3
       and ov7_audio['row']['borderStyle'] == 'dashed'
       and ov7_audio['row']['borderColor'] == ov7_audio['amber']
       and abs(ov7_audio['row']['left'] - audio_drag['expRow']['left']) < 1.0
       and abs(ov7_audio['row']['top'] - audio_drag['expRow']['top']) < 1.0
       and abs(ov7_audio['row']['width'] - audio_drag['expRow']['width']) < 1.0
       and abs(ov7_audio['row']['height'] - audio_drag['expRow']['height']) < 1.0
       and abs(ov7_audio['line']['left'] - audio_drag['expLine']['left']) < 1.0
       and abs(ov7_audio['line']['top'] - audio_drag['expLine']['top']) < 1.0
       and abs(ov7_audio['line']['height'] - audio_drag['expLine']['height']) < 1.0
       and abs(ov7_audio['line']['width'] - 2.0) < 0.5
       and ov7_audio['line']['bg'] == ov7_audio['amber']
       and ov7_audio['label']['text'] == audio_drag['expText'],
       'OV7a file dragover on audio track shows dashed amber row outline, 2 px start line, and exact read-out',
       {'gotText': ov7_audio.get('label', {}).get('text'), 'expText': audio_drag['expText'],
        'rowTop': ov7_audio.get('row', {}).get('top'), 'expTop': audio_drag['expRow']['top'],
        'lineLeft': ov7_audio.get('line', {}).get('left'), 'expLine': audio_drag['expLine']['left']})

    # 1c. File dragover over an instrument (MIDI) track shows ghost row & 'a new audio track'
    inst_drag = J(R, r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      const ii = S.tracks.findIndex(t => t.kind === 'inst');
      const targetBeat = 2;
      const x = X0 + (targetBeat - V.x) * V.ppb;
      const y = AY + TRY[ii] - V.y + V.th * 0.5;
      const cx = r.left + x * z, cy = r.top + y * z;
      const dt = window.__ov7FileDT(window.__ov7MakeWav('probe.wav', 440, 0.5));
      window.__ov7DispatchArr('dragover', cx, cy, dt);
      const b = Math.max(0, snapA(V.x + (Math.max(x, X0) - X0) / V.ppb, false));
      const P = barPos(b), sec = b * 60 / S.bpm, T = r.top / z;
      return {
        expText: 'bar ' + (P.bar + 1) + ' · beat ' + (Math.floor(P.inBar) + 1) + ' · ' + sec.toFixed(2) + ' s → a new audio track',
        expRowTop: T + ghostRowY(Math.min(S.tracks.length, ii + 1)),
      };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7_inst = J(R, "window.__ov7InspectArr()")
    ok(ov7_inst['el']['on']
       and ov7_inst['label']['text'] == inst_drag['expText']
       and abs(ov7_inst['row']['top'] - inst_drag['expRowTop']) < 1.0,
       'OV7a file dragover on an instrument track targets a new audio track ghost row below it',
       {'gotText': ov7_inst['label']['text'], 'expText': inst_drag['expText'],
        'rowTop': ov7_inst['row']['top'], 'expTop': inst_drag['expRowTop']})

    # 1d. File dragover below the last track (yy >= TOTH) targets a new audio track at ghostRowY(S.tracks.length)
    below_drag = J(R, r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      const Hh = r.height / z, T = r.top / z;
      const needY = TOTH - (Hh - AY) + 80;
      if (needY > V.y) { V.y = Math.round(needY); clampV(); dirty = true; }
      const y = AY + TOTH - V.y + 20;
      const x = X0 + (4 - V.x) * V.ppb;
      const cx = r.left + x * z, cy = r.top + y * z;
      const dt = window.__ov7FileDT(window.__ov7MakeWav('probe.wav', 440, 0.5));
      window.__ov7DispatchArr('dragover', cx, cy, dt);
      const b = Math.max(0, snapA(V.x + (Math.max(x, X0) - X0) / V.ppb, false));
      const P = barPos(b), sec = b * 60 / S.bpm;
      return {
        inBounds: y >= AY && y < Hh,
        cx, cy, b,
        expText: 'bar ' + (P.bar + 1) + ' · beat ' + (Math.floor(P.inBar) + 1) + ' · ' + sec.toFixed(2) + ' s → a new audio track',
        expRowTop: T + ghostRowY(S.tracks.length),
      };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7_below = J(R, "window.__ov7InspectArr()")
    ok(below_drag['inBounds'] and ov7_below['el']['on']
       and ov7_below['label']['text'] == below_drag['expText']
       and abs(ov7_below['row']['top'] - below_drag['expRowTop']) < 1.0,
       'OV7a file dragover below the last track targets a new audio track at ghostRowY(S.tracks.length)',
       {'inBounds': below_drag['inBounds'], 'gotText': ov7_below['label']['text'],
        'rowTop': ov7_below['row']['top'], 'expTop': below_drag['expRowTop']})

    # 1e. Read-out right-edge clamping (left <= L + W - 230)
    clamp_info = J(R, r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      const L = r.left / z, W = r.width / z, Hh = r.height / z;
      const cx = r.left + (W - 12) * z, cy = r.top + Math.min(Hh - 20, AY + 30) * z;
      window.__ov7DispatchArr('dragover', cx, cy, window.__ov7FileDT(window.__ov7MakeWav('probe.wav', 440, 0.5)));
      return { maxLeft: L + W - 230 };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7_clamp = J(R, "window.__ov7InspectArr()")
    ok(ov7_clamp['el']['on'] and ov7_clamp['label']['left'] <= clamp_info['maxLeft'] + 0.5,
       'OV7a clamps read-out label inside the right edge of #arr',
       {'left': ov7_clamp['label']['left'], 'maxLeft': clamp_info['maxLeft']})

    # 1f. Out-of-bounds dragover hides #ov7
    R(r"""(() => {
      const r = arr.getBoundingClientRect();
      window.__ov7DispatchArr('dragover', r.left - 25, r.top + 40, window.__ov7FileDT(window.__ov7MakeWav('probe.wav', 440, 0.5)));
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7_oob = J(R, "window.__ov7InspectArr()")
    ok(not ov7_oob['el']['on'], 'OV7a hides #ov7 when dragover coordinates are outside #arr', ov7_oob['el'])

    # 1g. Dismissal: dragleave inside #arr stays on; Escape, dragleave outside, and dragend hide #ov7
    R(r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      window.__ov7DispatchArr('dragover', r.left + (X0 + 80) * z, r.top + (AY + 25) * z, window.__ov7FileDT(window.__ov7MakeWav('probe.wav', 440, 0.5)));
    })()""")
    pg.evaluate(WAIT_FRAME)
    R("window.dispatchEvent(new DragEvent('dragleave', { bubbles: true, relatedTarget: arr }));")
    pg.evaluate(WAIT_FRAME)
    stay_in = J(R, "window.__ov7InspectArr()")['el']['on']

    R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));")
    pg.evaluate(WAIT_FRAME)
    after_esc = J(R, "window.__ov7InspectArr()")

    R(r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      window.__ov7DispatchArr('dragover', r.left + (X0 + 80) * z, r.top + (AY + 25) * z, window.__ov7FileDT(window.__ov7MakeWav('probe.wav', 440, 0.5)));
    })()""")
    pg.evaluate(WAIT_FRAME)
    on_again = J(R, "window.__ov7InspectArr()")['el']['on']
    R("window.dispatchEvent(new DragEvent('dragleave', { bubbles: true, relatedTarget: null }));")
    pg.evaluate(WAIT_FRAME)
    after_leave = J(R, "window.__ov7InspectArr()")['el']['on']

    R(r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      window.__ov7DispatchArr('dragover', r.left + (X0 + 80) * z, r.top + (AY + 25) * z, window.__ov7FileDT(window.__ov7MakeWav('probe.wav', 440, 0.5)));
    })()""")
    pg.evaluate(WAIT_FRAME)
    R("window.dispatchEvent(new DragEvent('dragend', { bubbles: true }));")
    pg.evaluate(WAIT_FRAME)
    after_end = J(R, "window.__ov7InspectArr()")['el']['on']

    ok(stay_in and not after_esc['el']['on'] and not after_esc['hasEv']
       and on_again and not after_leave and not after_end,
       'OV7a keeps #ov7 on for internal dragleave and hides on Escape, external dragleave, and dragend',
       {'stayIn': stay_in, 'afterEsc': after_esc['el']['on'], 'hasEv': after_esc['hasEv'],
        'onAgain': on_again, 'afterLeave': after_leave, 'afterEnd': after_end})

    # 1h. Real WAV drop onto audio track lands clip at the shown beat and hides #ov7
    drop_audio = J(R, r"""(() => {
      V.x = 0; V.y = 0; layoutRows(); dirty = true;
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      const ai = S.tracks.findIndex(t => t.name === 'OV7 Audio');
      const targetBeat = 4;
      const x = X0 + (targetBeat - V.x) * V.ppb;
      const y = AY + TRY[ai] - V.y + V.th * 0.5;
      const cx = r.left + x * z, cy = r.top + y * z;
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-audio.wav', 440, 0.5));
      window.__ov7DispatchArr('dragover', cx, cy, dt);
      const b = Math.max(0, snapA(V.x + (Math.max(x, X0) - X0) / V.ppb, false));
      return { cx, cy, b, tid: S.tracks[ai].id };
    })()""")
    pg.evaluate(WAIT_FRAME)
    R(f"""(() => {{
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-audio.wav', 440, 0.5));
      window.__ov7DispatchArr('drop', {drop_audio['cx']}, {drop_audio['cy']}, dt);
    }})()""")
    hidden_on_drop = not J(R, "window.__ov7InspectArr()")['el']['on']
    confirm_impq(pg)
    pg.wait_for_function(
        "() => AudioLab.run(\"S.tracks.some(t=>t.name==='OV7 Audio'&&t.clips.some(c=>c.name==='ov7-audio'))\")",
        timeout=10000,
    )
    dropped_clip = J(R, r"""(() => {
      const t = S.tracks.find(q => q.name === 'OV7 Audio');
      const c = t && t.clips.find(q => q.name === 'ov7-audio');
      return c ? { start: c.start, len: c.len, name: c.name, hasBuf: !!c.buf } : null;
    })()""")
    ok(hidden_on_drop and dropped_clip is not None
       and dropped_clip['hasBuf']
       and abs(dropped_clip['start'] - drop_audio['b']) < 1e-6,
       'OV7a real WAV drop on audio track hides #ov7 and lands clip at the exact shown beat',
       {'hidden': hidden_on_drop, 'clip': dropped_clip, 'expBeat': drop_audio['b']})

    # 1i. Real WAV drop below the last track creates a new audio track at the end with the clip
    drop_ghost = J(R, r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      const Hh = r.height / z;
      const needY = TOTH - (Hh - AY) + 80;
      if (needY > V.y) { V.y = Math.round(needY); clampV(); dirty = true; }
      const y = AY + TOTH - V.y + 20;
      const x = X0 + (6 - V.x) * V.ppb;
      const cx = r.left + x * z, cy = r.top + y * z;
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-ghost.wav', 330, 0.5));
      window.__ov7DispatchArr('dragover', cx, cy, dt);
      const b = Math.max(0, snapA(V.x + (Math.max(x, X0) - X0) / V.ppb, false));
      return { cx, cy, b, prevCount: S.tracks.length };
    })()""")
    pg.evaluate(WAIT_FRAME)
    R(f"""(() => {{
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-ghost.wav', 330, 0.5));
      window.__ov7DispatchArr('drop', {drop_ghost['cx']}, {drop_ghost['cy']}, dt);
    }})()""")
    confirm_impq(pg)
    pg.wait_for_function(
        "() => AudioLab.run(\"S.tracks.some(t=>t.kind==='audio'&&t.clips.some(c=>c.name==='ov7-ghost'))\")",
        timeout=10000,
    )
    ghost_res = J(R, r"""(() => {
      const last = S.tracks[S.tracks.length - 1];
      const c = last && last.clips.find(q => q.name === 'ov7-ghost');
      return { count: S.tracks.length, lastKind: last && last.kind, clip: c ? { start: c.start, name: c.name } : null };
    })()""")
    ok(ghost_res['count'] == drop_ghost['prevCount'] + 1
       and ghost_res['lastKind'] == 'audio'
       and ghost_res['clip'] is not None
       and abs(ghost_res['clip']['start'] - drop_ghost['b']) < 1e-6,
       'OV7a real WAV drop below the last track creates a new audio track with the clip at the shown beat',
       {'res': ghost_res, 'prevCount': drop_ghost['prevCount'], 'expBeat': drop_ghost['b']})

    # =========================================================================
    # PART 2: OV7b — Mixer window reference song drop target (#ov7m, v0.477)
    # =========================================================================
    mix_open = J(R, r"""(() => {
      while (FTR.slots.length) ftrRemove(0);
      openMixer();
      const w = document.querySelector('#mixWin:not([hidden])');
      if (w) w.classList.remove('mxcmp', 'mxnofx');
      renderMixer();
      return { open: !!w, refBuf: !!REF.buf, slots: FTR.slots.length };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(mix_open['open'] and not mix_open['refBuf'], 'Mixer window opens cleanly for OV7b checks', mix_open)

    # 2a. Non-audio file dragover on Mixer is rejected by ov7mAudio
    R(r"""(() => {
      const w = document.querySelector('#mixWin:not([hidden])');
      const target = w.querySelector('.fwb') || w;
      const dt = window.__ov7FileDT(new File(['hello'], 'notes.txt', { type: 'text/plain' }));
      target.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: dt }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    mix_non_audio = J(R, "window.__ov7InspectMix()")
    ok(not mix_non_audio['exists'], 'OV7b rejects non-audio file dragover over #mixWin', mix_non_audio)

    # 2b. Audio file dragover on Mixer shows #ov7m covering #mixWin with 'Drop to set the reference song'
    mix_do = J(R, r"""(() => {
      const w = document.querySelector('#mixWin:not([hidden])');
      const target = w.querySelector('.fwb') || w;
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-ref.wav', 220, 0.5));
      const ev = new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: dt });
      target.dispatchEvent(ev);
      return { defaultPrevented: ev.defaultPrevented };
    })()""")
    pg.evaluate(WAIT_FADE)
    ov7m_set = J(R, "window.__ov7InspectMix()")
    ok(mix_do['defaultPrevented'] and ov7m_set['exists'] and ov7m_set['inBody'] and ov7m_set['sameRef']
       and ov7m_set['el']['on'] and ov7m_set['el']['opacity'] > 0.99
       and ov7m_set['el']['position'] == 'fixed'
       and ov7m_set['el']['pointerEvents'] == 'none'
       and ov7m_set['el']['zIndex'] == '9000'
       and ov7m_set['el']['borderStyle'] == 'dashed'
       and ov7m_set['el']['borderColor'] == ov7m_set['amber']
       and abs(ov7m_set['el']['left'] - ov7m_set['mixRect']['left']) < 1.5
       and abs(ov7m_set['el']['top'] - ov7m_set['mixRect']['top']) < 1.5
       and abs(ov7m_set['el']['width'] - ov7m_set['mixRect']['width']) < 1.5
       and abs(ov7m_set['el']['height'] - ov7m_set['mixRect']['height']) < 1.5
       and ov7m_set['el']['text'] == 'Drop to set the reference song',
       'OV7b audio dragover over Mixer shows dashed amber #ov7m covering #mixWin with "Drop to set the reference song"',
       {'dp': mix_do['defaultPrevented'], 'el': ov7m_set.get('el'), 'mixRect': ov7m_set.get('mixRect')})

    # 2c. Dismissal: internal dragleave stays on; Escape and external dragleave hide #ov7m
    R(r"""(() => {
      const w = document.querySelector('#mixWin:not([hidden])');
      const inner = w.querySelector('.fwb') || w;
      window.dispatchEvent(new DragEvent('dragleave', { bubbles: true, relatedTarget: inner }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    m_stay = J(R, "window.__ov7InspectMix()")['el']['on']

    R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));")
    pg.evaluate(WAIT_FRAME)
    m_esc = J(R, "window.__ov7InspectMix()")['el']['on']

    R(r"""(() => {
      const w = document.querySelector('#mixWin:not([hidden])');
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-ref.wav', 220, 0.5));
      (w.querySelector('.fwb') || w).dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: dt }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    m_re = J(R, "window.__ov7InspectMix()")['el']['on']
    R("window.dispatchEvent(new DragEvent('dragleave', { bubbles: true, relatedTarget: null }));")
    pg.evaluate(WAIT_FRAME)
    m_leave = J(R, "window.__ov7InspectMix()")['el']['on']
    ok(m_stay and not m_esc and m_re and not m_leave,
       'OV7b keeps #ov7m on for internal dragleave and hides on Escape and external dragleave',
       {'stay': m_stay, 'esc': m_esc, 're': m_re, 'leave': m_leave})

    # 2d. Dropping a non-audio file on Mixer does NOT call refLoad
    R(r"""(() => {
      const w = document.querySelector('#mixWin:not([hidden])');
      const dt = window.__ov7FileDT(new File(['hello'], 'notes.txt', { type: 'text/plain' }));
      (w.querySelector('.fwb') || w).dispatchEvent(new DragEvent('drop', { bubbles: true, cancelable: true, dataTransfer: dt }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    non_ref_res = J(R, "{slots: FTR.slots.length, hasBuf: !!REF.buf}")
    ok(non_ref_res['slots'] == 0 and not non_ref_res['hasBuf'],
       'OV7b ignores non-audio file drop on #mixWin', non_ref_res)

    # 2e. Dropping a real WAV on Mixer hides #ov7m and loads it as the active reference song
    R(r"""(() => {
      const w = document.querySelector('#mixWin:not([hidden])');
      const target = w.querySelector('.fwb') || w;
      const dt1 = window.__ov7FileDT(window.__ov7MakeWav('ov7-ref.wav', 220, 0.5));
      target.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: dt1 }));
      const dt2 = window.__ov7FileDT(window.__ov7MakeWav('ov7-ref.wav', 220, 0.5));
      target.dispatchEvent(new DragEvent('drop', { bubbles: true, cancelable: true, dataTransfer: dt2 }));
    })()""")
    ov7m_drop_hidden = not J(R, "window.__ov7InspectMix()")['el']['on']
    pg.wait_for_function("() => AudioLab.run('REF.on && !!REF.buf && REF.name === \"ov7-ref\"')", timeout=10000)
    ref_loaded = J(R, "{on: REF.on, name: REF.name, hasBuf: !!REF.buf, slots: FTR.slots.length}")
    ok(ov7m_drop_hidden and ref_loaded['on'] and ref_loaded['hasBuf']
       and ref_loaded['name'] == 'ov7-ref' and ref_loaded['slots'] == 1,
       'OV7b real WAV drop on Mixer hides #ov7m and loads it as the active reference song',
       {'hidden': ov7m_drop_hidden, 'ref': ref_loaded})

    # 2f. Subsequent audio dragover over Mixer shows 'Drop to replace the reference song “ov7-ref”'
    R(r"""(() => {
      const w = document.querySelector('#mixWin:not([hidden])');
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-ref2.wav', 330, 0.5));
      (w.querySelector('.fwb') || w).dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: dt }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7m_rep = J(R, "window.__ov7InspectMix()")
    R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true })); while (FTR.slots.length) ftrRemove(0);")
    pg.evaluate(WAIT_FRAME)
    ok(ov7m_rep['el']['on'] and ov7m_rep['el']['text'] == 'Drop to replace the reference song “ov7-ref”',
       'OV7b shows "Drop to replace the reference song “ov7-ref”" when a reference is already loaded',
       ov7m_rep['el'])

    # =========================================================================
    # PART 3: OV7 keyboard alternative — arr.placeAudio (v0.488)
    # =========================================================================
    cmd_meta = J(R, r"""(() => {
      const c = xtCommands().get('arr.placeAudio');
      return c ? { id: c.id, name: c.name, group: c.group, defaultKey: c.defaultKey, gesture: c.gesture } : null;
    })()""")
    ok(cmd_meta is not None and cmd_meta['id'] == 'arr.placeAudio'
       and cmd_meta['group'] == 'arr'
       and cmd_meta['name'] == 'Place an audio file at the playhead…'
       and cmd_meta['defaultKey'] == '' and not cmd_meta['gesture'],
       'OV7 keyboard command arr.placeAudio is registered in xtCommands() with no default key',
       cmd_meta)

    # 3a. Command Palette search 'place audio' + Enter on selected audio track at playhead beat 8
    R(r"""(() => {
      const t = S.tracks.find(q => q.name === 'OV7 Audio');
      selT = t.id;
      pos = 8;
      const fi = document.getElementById('file');
      window.__ov7OrigFileClick = fi.click;
      window.__ov7FileClicks = 0;
      fi.click = function() { window.__ov7FileClicks++; };
      ovPalOpen();
    })()""")
    pg.evaluate(WAIT_FRAME)
    pg.locator('#ovPal input').fill('place audio')
    pg.evaluate(WAIT_FRAME)
    pal_top = J(R, r"""(() => {
      const row = document.getElementById('ovpo0');
      const topCmd = OV_K1 && OV_K1.rows && OV_K1.rows[0];
      return {
        open: !!(OV_K1 && OV_K1.el && !OV_K1.el.hidden),
        topId: topCmd ? topCmd.id : null,
        topText: row ? row.querySelector('.ovl').textContent : null,
        topKey: row ? row.querySelector('kbd').textContent : null,
      };
    })()""")
    pg.locator('#ovPal input').press('Enter')
    pg.evaluate(WAIT_FRAME)
    pal_ran = J(R, r"""(() => {
      const t = S.tracks.find(q => q.name === 'OV7 Audio');
      return {
        palHidden: !!(OV_K1 && OV_K1.el && OV_K1.el.hidden),
        clicks: window.__ov7FileClicks,
        fileTarget: fileTarget ? Object.assign({}, fileTarget) : null,
        expTid: t ? t.id : null,
      };
    })()""")
    ok(pal_top['open'] and pal_top['topId'] == 'arr.placeAudio'
       and pal_top['topText'] == 'Place an audio file at the playhead…'
       and pal_top['topKey'] == ''
       and pal_ran['palHidden'] and pal_ran['clicks'] == 1
       and pal_ran['fileTarget'] is not None
       and pal_ran['fileTarget']['tid'] == pal_ran['expTid']
       and pal_ran['fileTarget']['at'] == 8,
       'Command Palette "place audio" + Enter triggers #file targeting selected audio track at playhead beat 8',
       {'top': pal_top, 'ran': pal_ran})

    # Feed WAV to #file and confirm clip lands on 'OV7 Audio' at beat 8
    R(r"""(() => {
      const fi = document.getElementById('file');
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-kbd.wav', 520, 0.5));
      fi.files = dt.files;
      fi.dispatchEvent(new Event('change'));
    })()""")
    confirm_impq(pg)
    pg.wait_for_function(
        "() => AudioLab.run(\"S.tracks.some(t=>t.name==='OV7 Audio'&&t.clips.some(c=>c.name==='ov7-kbd'))\")",
        timeout=10000,
    )
    kbd_clip = J(R, r"""(() => {
      const t = S.tracks.find(q => q.name === 'OV7 Audio');
      const c = t && t.clips.find(q => q.name === 'ov7-kbd');
      return { clip: c ? { start: c.start, name: c.name } : null, ftCleared: fileTarget === null };
    })()""")
    ok(kbd_clip['clip'] is not None and abs(kbd_clip['clip']['start'] - 8) < 1e-6 and kbd_clip['ftCleared'],
       'OV7 keyboard placement lands chosen WAV on the selected audio track at beat 8',
       kbd_clip)

    # 3b. Running arr.placeAudio while an instrument track is selected targets a new audio track at playhead beat 4
    kbd_new_target = J(R, r"""(() => {
      const inst = S.tracks.find(q => q.kind === 'inst');
      selT = inst.id;
      pos = 4;
      const prevCount = S.tracks.length;
      const okRun = runCommand('arr.placeAudio', 'test');
      return {
        okRun,
        prevCount,
        clicks: window.__ov7FileClicks,
        fileTarget: fileTarget ? Object.assign({}, fileTarget) : null,
      };
    })()""")
    R(r"""(() => {
      const fi = document.getElementById('file');
      const dt = window.__ov7FileDT(window.__ov7MakeWav('ov7-kbd-new.wav', 600, 0.5));
      fi.files = dt.files;
      fi.dispatchEvent(new Event('change'));
    })()""")
    confirm_impq(pg)
    pg.wait_for_function(
        "() => AudioLab.run(\"S.tracks.some(t=>t.kind==='audio'&&t.clips.some(c=>c.name==='ov7-kbd-new'))\")",
        timeout=10000,
    )
    kbd_new_res = J(R, r"""(() => {
      const fi = document.getElementById('file');
      if (window.__ov7OrigFileClick) fi.click = window.__ov7OrigFileClick;
      const last = S.tracks[S.tracks.length - 1];
      const c = last && last.clips.find(q => q.name === 'ov7-kbd-new');
      return { count: S.tracks.length, lastKind: last && last.kind, clip: c ? { start: c.start, name: c.name } : null };
    })()""")
    ok(kbd_new_target['okRun'] and kbd_new_target['clicks'] == 2
       and kbd_new_target['fileTarget'] is not None
       and kbd_new_target['fileTarget']['tid'] is None
       and kbd_new_target['fileTarget']['at'] == 4
       and kbd_new_res['count'] == kbd_new_target['prevCount'] + 1
       and kbd_new_res['lastKind'] == 'audio'
       and kbd_new_res['clip'] is not None
       and abs(kbd_new_res['clip']['start'] - 4) < 1e-6,
       'OV7 arr.placeAudio on a MIDI track creates a new audio track and places the WAV at playhead beat 4',
       {'target': kbd_new_target, 'res': kbd_new_res})

    # =========================================================================
    # PART 4: OV7c — Mixer device rack drop targets (#ov7d, v0.493)
    # =========================================================================
    rack_setup = J(R, r"""(() => {
      const tSrc = mkTrack('audio', null, 'OV7 Src');
      const rev = mkFx('reverb'), dly = mkFx('delay');
      tSrc.fx.push(rev, dly);
      const tDst = mkTrack('audio', null, 'OV7 Dst');
      const eq = mkFx('eq'), cmp = mkFx('comp');
      tDst.fx.push(eq, cmp);
      const tEmp = mkTrack('audio', null, 'OV7 Empty');
      S.tracks.unshift(tSrc, tDst, tEmp);
      openMixer();
      const w = document.querySelector('#mixWin:not([hidden])');
      if (w) w.classList.remove('mxcmp', 'mxnofx');
      renderMixer();
      return {
        srcId: tSrc.id, revId: rev.id, dlyId: dly.id,
        dstId: tDst.id, eqId: eq.id, cmpId: cmp.id,
        empId: tEmp.id,
        revName: (FXDEF.reverb && FXDEF.reverb.name) || 'device',
      };
    })()""")
    pg.evaluate(WAIT_FRAME)

    # 4a. Start dragging reverb slot from OV7 Src and dragover OV7 Dst slot 2 (comp)
    rack_slot2 = J(R, r"""(() => {
      const srcSlot = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[0].id}"] .slot[data-fid="${S.tracks[0].fx[0].id}"]`);
      const dstSlot2 = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[1].id}"] .slot[data-fid="${S.tracks[1].fx[1].id}"]`);
      srcSlot.dispatchEvent(new DragEvent('dragstart', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
      dstSlot2.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
      const r = dstSlot2.getBoundingClientRect(), z = ZOOM || 1;
      return {
        expLine: { left: r.left / z, top: r.top / z - 1, width: r.width / z },
      };
    })()""")
    pg.evaluate(WAIT_FADE)
    ov7d_s2 = J(R, "window.__ov7InspectDev()")
    exp_move_s2 = f"Move {rack_setup['revName']} to OV7 Dst, slot 2"
    ok(ov7d_s2['exists'] and ov7d_s2['inBody'] and ov7d_s2['sameRef']
       and ov7d_s2['src'] == {'tid': rack_setup['srcId'], 'fid': rack_setup['revId']}
       and ov7d_s2['el']['on'] and ov7d_s2['el']['opacity'] > 0.99
       and ov7d_s2['el']['position'] == 'fixed'
       and ov7d_s2['el']['pointerEvents'] == 'none'
       and ov7d_s2['el']['zIndex'] == '9000'
       and abs(ov7d_s2['line']['height'] - 2.0) < 0.5
       and ov7d_s2['line']['bg'] == ov7d_s2['amber']
       and abs(ov7d_s2['line']['left'] - rack_slot2['expLine']['left']) < 1.5
       and abs(ov7d_s2['line']['top'] - rack_slot2['expLine']['top']) < 1.5
       and abs(ov7d_s2['line']['width'] - rack_slot2['expLine']['width']) < 1.5
       and ov7d_s2['label']['text'] == exp_move_s2,
       'OV7c dragover on target strip slot 2 shows amber insertion line and "Move <fx> to OV7 Dst, slot 2"',
       {'got': ov7d_s2.get('label'), 'exp': exp_move_s2, 'line': ov7d_s2.get('line'), 'expLine': rack_slot2['expLine']})

    # 4b. Dragover on .slot.add (append to end of OV7 Dst -> slot 3, bottom of last slot)
    rack_end = J(R, r"""(() => {
      const dstAdd = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[1].id}"] .slot.add`);
      const lastSlot = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[1].id}"] .slot[data-fid="${S.tracks[1].fx[1].id}"]`);
      dstAdd.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
      const r = lastSlot.getBoundingClientRect(), z = ZOOM || 1;
      return { expTop: r.bottom / z - 1 };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7d_end = J(R, "window.__ov7InspectDev()")
    ok(ov7d_end['el']['on']
       and ov7d_end['label']['text'] == f"Move {rack_setup['revName']} to OV7 Dst, slot 3"
       and abs(ov7d_end['line']['top'] - rack_end['expTop']) < 1.5,
       'OV7c dragover on .slot.add targets end of rack (slot 3) at the bottom of the last slot',
       {'label': ov7d_end['label']['text'], 'top': ov7d_end['line']['top'], 'expTop': rack_end['expTop']})

    # 4c. Alt and Shift modifiers switch label from Move to Copy
    R(r"""(() => {
      const dstSlot2 = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[1].id}"] .slot[data-fid="${S.tracks[1].fx[1].id}"]`);
      dstSlot2.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, altKey: true, dataTransfer: new DataTransfer() }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7d_alt = J(R, "window.__ov7InspectDev()")
    R(r"""(() => {
      const dstSlot1 = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[1].id}"] .slot[data-fid="${S.tracks[1].fx[0].id}"]`);
      dstSlot1.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, shiftKey: true, dataTransfer: new DataTransfer() }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7d_shift = J(R, "window.__ov7InspectDev()")
    ok(ov7d_alt['el']['on']
       and ov7d_alt['label']['text'] == f"Copy {rack_setup['revName']} to OV7 Dst, slot 2"
       and ov7d_shift['el']['on']
       and ov7d_shift['label']['text'] == f"Copy {rack_setup['revName']} to OV7 Dst, slot 1",
       'OV7c switches label to Copy when Alt or Shift is held during dragover',
       {'alt': ov7d_alt['label']['text'], 'shift': ov7d_shift['label']['text']})

    # 4d. Empty rack (OV7 Empty) targets slot 1 at rack top + 2; own slot without Alt/Shift targets end of own rack
    rack_emp = J(R, r"""(() => {
      const empRack = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[2].id}"]`);
      empRack.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
      const zr = empRack.getBoundingClientRect(), z = ZOOM || 1;
      return { expTop: (zr.top + 2) / z - 1 };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7d_emp = J(R, "window.__ov7InspectDev()")
    R(r"""(() => {
      const ownSlot = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[0].id}"] .slot[data-fid="${S.tracks[0].fx[0].id}"]`);
      ownSlot.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov7d_own = J(R, "window.__ov7InspectDev()")
    ok(ov7d_emp['el']['on']
       and ov7d_emp['label']['text'] == f"Move {rack_setup['revName']} to OV7 Empty, slot 1"
       and abs(ov7d_emp['line']['top'] - rack_emp['expTop']) < 1.5
       and ov7d_own['el']['on']
       and ov7d_own['label']['text'] == f"Move {rack_setup['revName']} to OV7 Src, slot 3",
       'OV7c handles empty racks (slot 1 at rack top) and own slot without modifier (end of own rack)',
       {'emp': ov7d_emp['label']['text'], 'empTop': ov7d_emp['line']['top'], 'expTop': rack_emp['expTop'],
        'own': ov7d_own['label']['text']})

    # 4e. Dismissal: dragover outside .mxi, Escape, and external dragleave hide #ov7d
    R(r"""(() => {
      const hdr = document.querySelector('#mixWin .fwh') || document.getElementById('mixWin');
      hdr.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    d_out = J(R, "window.__ov7InspectDev()")['el']['on']

    R(r"""(() => {
      const dstSlot2 = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[1].id}"] .slot[data-fid="${S.tracks[1].fx[1].id}"]`);
      dstSlot2.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    d_re1 = J(R, "window.__ov7InspectDev()")['el']['on']
    R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));")
    pg.evaluate(WAIT_FRAME)
    d_esc = J(R, "window.__ov7InspectDev()")['el']['on']

    R(r"""(() => {
      const dstSlot2 = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[1].id}"] .slot[data-fid="${S.tracks[1].fx[1].id}"]`);
      dstSlot2.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
    })()""")
    pg.evaluate(WAIT_FRAME)
    d_re2 = J(R, "window.__ov7InspectDev()")['el']['on']
    R("window.dispatchEvent(new DragEvent('dragleave', { bubbles: true, relatedTarget: null }));")
    pg.evaluate(WAIT_FRAME)
    d_leave = J(R, "window.__ov7InspectDev()")['el']['on']
    ok(not d_out and d_re1 and not d_esc and d_re2 and not d_leave,
       'OV7c hides #ov7d on dragover outside .mxi, Escape, and external dragleave',
       {'out': d_out, 're1': d_re1, 'esc': d_esc, 're2': d_re2, 'leave': d_leave})

    # 4f. Alt+drop copies device into target slot 2 while keeping source intact; plain drop moves device to empty rack
    copy_drop = J(R, r"""(() => {
      const dstSlot2 = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[1].id}"] .slot[data-fid="${S.tracks[1].fx[1].id}"]`);
      dstSlot2.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, altKey: true, dataTransfer: new DataTransfer() }));
      dstSlot2.dispatchEvent(new DragEvent('drop', { bubbles: true, cancelable: true, altKey: true, dataTransfer: new DataTransfer() }));
      document.dispatchEvent(new DragEvent('dragend', { bubbles: true }));
      return {
        srcTypes: S.tracks[0].fx.map(f => f.type),
        dstTypes: S.tracks[1].fx.map(f => f.type),
        srcCleared: OV7D.src === null,
        hidden: !(OV7D.el && OV7D.el.classList.contains('on')),
      };
    })()""")
    pg.evaluate(WAIT_FRAME)
    move_drop = J(R, r"""(() => {
      const srcSlot = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[0].id}"] .slot[data-fid="${S.tracks[0].fx[0].id}"]`);
      const empRack = document.querySelector(`#mixWin .mxi[data-tid="${S.tracks[2].id}"]`);
      srcSlot.dispatchEvent(new DragEvent('dragstart', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
      empRack.dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
      empRack.dispatchEvent(new DragEvent('drop', { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }));
      document.dispatchEvent(new DragEvent('dragend', { bubbles: true }));
      return {
        srcTypes: S.tracks[0].fx.map(f => f.type),
        empTypes: S.tracks[2].fx.map(f => f.type),
        srcCleared: OV7D.src === null,
        hidden: !(OV7D.el && OV7D.el.classList.contains('on')),
      };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(copy_drop['hidden'] and copy_drop['srcCleared']
       and copy_drop['srcTypes'] == ['reverb', 'delay']
       and copy_drop['dstTypes'] == ['eq', 'reverb', 'comp']
       and move_drop['hidden'] and move_drop['srcCleared']
       and move_drop['srcTypes'] == ['delay']
       and move_drop['empTypes'] == ['reverb'],
       'OV7c drop hides #ov7d, clears OV7D.src on dragend, copies on Alt+drop, and moves on plain drop',
       {'copy': copy_drop, 'move': move_drop})

    # =========================================================================
    # PART 5: Reduce motion (body.lkm1), Light mode (body.lite), Light theme
    # =========================================================================
    R("UI.lkMotion = 'signal'; lkApply();")
    pg.evaluate(WAIT_FRAME)
    lkm = J(R, r"""(() => {
      const f = id => { const e = document.getElementById(id), cs = e && getComputedStyle(e); return cs ? { p: cs.transitionProperty, d: cs.transitionDuration } : null; };
      return { lkm1: document.body.classList.contains('lkm1'), a: f('ov7'), m: f('ov7m'), d: f('ov7d') };
    })()""")
    R("UI.lkMotion = window.__ov7Save.lkMotion || 'ambient'; lkApply();")
    pg.evaluate(WAIT_FRAME)
    ok(lkm['lkm1']
       and all(lkm[k] and (lkm[k]['p'] == 'none' or lkm[k]['d'] == '0s') for k in ('a', 'm', 'd')),
       'Signal-only motion (body.lkm1) disables fade transition on #ov7, #ov7m, and #ov7d',
       lkm)

    R("if (typeof pmSetStop === 'function') pmSetStop(1);")
    pg.evaluate(WAIT_FRAME)
    R(r"""(() => {
      const r = arr.getBoundingClientRect(), z = ZOOM || 1;
      window.__ov7DispatchArr('dragover', r.left + (X0 + 80) * z, r.top + (AY + 25) * z, window.__ov7FileDT(window.__ov7MakeWav('lite.wav', 440, 0.5)));
    })()""")
    pg.evaluate(WAIT_FRAME)
    lite = J(R, r"""(() => {
      const f = id => { const e = document.getElementById(id), cs = e && getComputedStyle(e); return cs ? { p: cs.transitionProperty, d: cs.transitionDuration } : null; };
      return {
        lite: document.body.classList.contains('lite'),
        aOn: !!(OV7.el && OV7.el.classList.contains('on')),
        aOp: OV7.el ? parseFloat(getComputedStyle(OV7.el).opacity) : 0,
        a: f('ov7'), m: f('ov7m'), d: f('ov7d'),
      };
    })()""")
    R(r"""(() => {
      ov7Hide();
      const q = window.__ov7Save;
      if (q && q.pm && typeof pmApply === 'function') {
        UI.pm = JSON.parse(JSON.stringify(q.pm));
        UI.liteMan = q.liteMan;
        pmApply();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(lite['lite'] and lite['aOn'] and lite['aOp'] > 0.99
       and all(lite[k] and (lite[k]['p'] == 'none' or lite[k]['d'] == '0s') for k in ('a', 'm', 'd')),
       'Light performance mode (body.lite) disables fade transitions and keeps #ov7 visible on dragover',
       lite)

    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R(r"""(() => {
          window.__ov7PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() };
          lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');
          const r = arr.getBoundingClientRect(), z = ZOOM || 1;
          window.__ov7DispatchArr('dragover', r.left + (X0 + 80) * z, r.top + (AY + 25) * z, window.__ov7FileDT(window.__ov7MakeWav('lt.wav', 440, 0.5)));
          const w = document.querySelector('#mixWin:not([hidden])');
          if (w) (w.querySelector('.fwb') || w).dispatchEvent(new DragEvent('dragover', { bubbles: true, cancelable: true, dataTransfer: window.__ov7FileDT(window.__ov7MakeWav('lt.wav', 440, 0.5)) }));
        })()""")
        pg.evaluate(WAIT_FADE)
        ltm = J(R, "{a: window.__ov7InspectArr(), m: window.__ov7InspectMix()}")
        R(r"""(() => {
          ov7Hide(); ov7mHide(); ov7dHide();
          if (window.__ov7PrevTm && window.__ov7PrevTm.id) lfTmPick(window.__ov7PrevTm.id, window.__ov7PrevTm.mode || 'dark');
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(ltm['a']['el']['on'] and ltm['a']['el']['opacity'] > 0.99
           and ltm['a']['row']['borderColor'] == ltm['a']['amber']
           and ltm['m']['el']['on'] and ltm['m']['el']['opacity'] > 0.99
           and ltm['m']['el']['borderColor'] == ltm['m']['amber'],
           'Light theme keeps #ov7 and #ov7m visible with their amber borders',
           {'aOp': ltm['a']['el']['opacity'], 'mOp': ltm['m']['el']['opacity']})

    # Cleanup & error check
    R(r"""(() => {
      ov7Hide(); ov7mHide(); ov7dHide();
      const w = document.getElementById('mixWin');
      if (w) w.hidden = true;
    })()""")
    pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
