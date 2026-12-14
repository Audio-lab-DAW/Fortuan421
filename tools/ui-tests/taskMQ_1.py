#!/usr/bin/env python3
# for: task MQ
# changed by task HVO (14 Dec 2026): step 4, the map is measured after Stop, not while playing
# target: task MQ 1 (master loudness map: instant edit response, undo restore, effects ignored, play-time updates, status label)
"""Task MQ 1: the master loudness map reacts at once to edits, ignores effect-only edits,
   restores the previous measurement on undo without re-rendering, keeps measuring while playing,
   pauses during a pointer drag, and displays 'updating n %' / 'up to date'.
   python3 tools/ui-tests/taskMQ_1.py [index.html] [out dir]"""

import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))

HOOKS = r"""(()=>{
  window.__mq = { renders: 0, ests: [] };
  window.__mqLu1 = () => {
    const D = MAP.d;
    if (!D || D.N < 120) return -120;
    let s = 0, c = 0;
    for (let q = 72; q < 120; q++) {
      if (D.lu[q] > -100) { s += D.lu[q]; c++; }
    }
    return c ? s / c : -120;
  };
  window.__mqLabel = () => {
    const texts = [];
    const g = {
      save() {},
      restore() {},
      measureText: () => ({ width: 80 }),
      fillText(s) { texts.push(String(s)); }
    };
    const oldChk = MPQ.chk;
    MPQ.chk = performance.now();
    try {
      layoutRows();
      V.y = 0;
      mpqState(g, 1600, 1000);
    } finally {
      MPQ.chk = oldChk;
    }
    return texts.join('');
  };
  const _origRender = renderMix;
  renderMix = function () {
    window.__mq.renders++;
    return _origRender.apply(this, arguments);
  };
  const _origEst = mapEstimate;
  mapEstimate = function () {
    const r = _origEst.apply(this, arguments);
    try {
      const D = MAP.d;
      if (D && D.N >= 192) {
        let s = 0, c = 0, st3 = 0, scS = 0, scC = 0;
        for (let q = 72; q < 120; q++) {
          if (D.lu[q] > -100) { s += D.lu[q]; c++; }
          if (D.st[q] === 3) st3++;
          if (D.sc[q] > 0) { scS += D.sc[q]; scC++; }
        }
        window.__mq.ests.push({
          t: performance.now(),
          todo: MPQ.todo,
          nch: MPQ.nch,
          sf: Array.from(D.sf || []),
          st0: D.st[8],
          st1: D.st[80],
          st2: D.st[140],
          st3,
          lu1: c ? s / c : -120,
          sc1: scC ? scS / scC : 0,
          label: window.__mqLabel()
        });
      }
    } catch (e) {}
    return r;
  };
})()"""

BUILD = r"""(()=>{
  const subNotes = [];
  for (let i = 0; i < 12; i++) subNotes.push({ p: 48, s: i * 4, l: 4, v: 0.85 });
  const kickNotes = [];
  for (let i = 0; i < 12; i++) kickNotes.push({ p: 36, s: i, l: 0.5, v: 0.9 });
  AudioLab.build({
    name: 'MQ1 Test',
    bpm: 120,
    tracks: [
      { kind: 'inst', preset: 'sub', name: 'Sub', vol: 0.8, fx: [{ type: 'eq' }, { type: 'comp' }],
        clips: [{ start: 0, len: 48, name: 'Sub 48', notes: subNotes }] },
      { kind: 'inst', preset: 'kick', name: 'Kick', vol: 0.8, fx: [],
        clips: [{ start: 0, len: 12, name: 'Kick 12', notes: kickNotes }] }
    ]
  });
  MAP.d = null;
  UNDO = [];
  REDO = [];
  mapSchedule(50);
  return S.tracks.length;
})()"""

with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))

    ok(R("typeof MPQ==='object'&&typeof mpqScale==='function'&&typeof mpqHashes==='function'&&typeof mpqState==='function'&&typeof mpqHands==='function'"),
       'task MQ 1 functions and state exist')

    R(HOOKS)
    ok(R(BUILD) == 2, 'built 3-chunk (48-beat) test song')
    pg.wait_for_function(
        "()=>AudioLab.run('!!(MAP.d && !MPQ.run && !MAP.tm && !MAP.et && MPQ.todo===0 && MAP.d.N===192 && MAP.d.st.every(x=>x===2))')",
        timeout=60000
    )

    st0 = J("{nch:MPQ.nch,todo:MPQ.todo,lu1:window.__mqLu1(),gen:MPQ.gen,label:window.__mqLabel()}")
    ok(st0['nch'] == 3 and st0['todo'] == 0 and -45 < st0['lu1'] < 0,
       'initial 3-chunk song measured cleanly', st0)
    ok('up to date' in st0['label'], 'status label reads up to date when measured', st0['label'])

    # 1. Effect knob changes do not invalidate the loudness map (fast render has no effects)
    R("window.__mq.renders=0;window.__mq.ests=[]")
    gen0 = st0['gen']
    R("S.tracks[0].fx[0].p.bands[2].g=6;S.tracks[0].fx[0].p.out=3;S.tracks[0].fx[1].p.threshold=-24;S.tracks[0].fx[1].p.makeup=8;changed(false)")
    pg.wait_for_timeout(450)
    fx = J("{todo:MPQ.todo,gen:MPQ.gen,all2:MAP.d.st.every(x=>x===2),renders:window.__mq.renders,label:window.__mqLabel()}")
    ok(fx['todo'] == 0 and fx['gen'] == gen0 and fx['all2'] and fx['renders'] == 0 and 'up to date' in fx['label'],
       'turning effect knobs keeps the map up to date with zero re-renders', fx)

    # 2. Moving a track fader answers at once by scaling measured cells (dim), then re-measures bright
    R("window.__mq.renders=0;window.__mq.ests=[]")
    pre = J("{lu1:window.__mqLu1(),gen:MPQ.gen,uv:uvXQuick()}")
    R("pushUndo();S.tracks[0].vol=0.4;changed(false)")
    pg.wait_for_function(
        "()=>AudioLab.run('!!(window.__mq.ests.length>0 && !MPQ.run && !MAP.tm && !MAP.et && MPQ.todo===0 && MAP.d.st.every(x=>x===2))')",
        timeout=60000
    )
    est = J("window.__mq.ests[0]")
    post = J("{todo:MPQ.todo,all2:MAP.d.st.every(x=>x===2),sf0:MAP.d.sf.every(x=>!x),sc1:MAP.d.sc[80],renders:window.__mq.renders,lu1:window.__mqLu1(),gen:MPQ.gen,uv:uvXQuick(),label:window.__mqLabel()}")
    ok(est['st3'] == 48 and len(est['sf']) >= 2 and est['sf'][1] == 1 and abs(est['sc1'] - 0.5) < 0.02,
       'fader move immediately scales measured cells and marks them dimmed (st=3, sf=1)', est)
    ok(-6.3 < (est['lu1'] - pre['lu1']) < -5.7,
       'instant scaled estimate drops ~6.0 dB on fader halve', [pre['lu1'], est['lu1']])
    ok('updating' in est['label'] and est['todo'] == 3,
       'status label shows updating while chunks are out of date', [est['todo'], est['label']])
    ok(post['todo'] == 0 and post['all2'] and post['sf0'] and abs(post['sc1'] - 1) < 1e-6 and post['renders'] == 3 and 'up to date' in post['label'],
       'all 3 chunks re-measure bright and status label returns to up to date', post)
    ok(abs(post['lu1'] - est['lu1']) < 0.5,
       're-measured loudness agrees closely with the instant scaled estimate', [est['lu1'], post['lu1']])
    ok(post['gen'] > pre['gen'] and post['uv'] != pre['uv'],
       'MPQ.gen and uvXQuick update when map values change', [pre['gen'], post['gen'], pre['uv'], post['uv']])

    # 3. Undoing an unmeasured edit brings back the bright measurement at once with zero re-renders
    pre_undo_lu = post['lu1']
    R("pushUndo();S.tracks[0].vol=0.2;mapSchedule(5000)")
    pg.wait_for_function(
        "()=>AudioLab.run('MPQ.todo===3 && MAP.d.sf[1]===1 && MAP.d.st[80]===3')",
        timeout=10000
    )
    R("window.__mq.renders=0;undo()")
    pg.wait_for_function(
        "()=>AudioLab.run('!MPQ.run && !MAP.tm && !MAP.et && MPQ.todo===0 && MAP.d.st.every(x=>x===2)')",
        timeout=10000
    )
    u = J("{todo:MPQ.todo,all2:MAP.d.st.every(x=>x===2),sf0:MAP.d.sf.every(x=>!x),sc1:MAP.d.sc[80],renders:window.__mq.renders,lu1:window.__mqLu1(),label:window.__mqLabel()}")
    ok(u['todo'] == 0 and u['all2'] and u['sf0'] and abs(u['sc1'] - 1) < 1e-6 and u['renders'] == 0 and 'up to date' in u['label'],
       'undo restores previous measurement to bright immediately without re-rendering', u)
    ok(abs(u['lu1'] - pre_undo_lu) < 0.01,
       'undo restores exact prior LUFS values', [pre_undo_lu, u['lu1']])

    # 4. Task HVO (14 Dec 2026): no offline render while playing; the estimate follows at once, the measurement waits for Stop.
    #    Muting a track with clips only in chunk 0 then re-measures only chunk 0.
    R("UI.countIn=false;S.click=false;S.loop=true;ensureCtx();ctx.resume();pos=0;start()")
    ok(R("play.on") is True, 'playback started')
    R("window.__mq.renders=0;window.__mq.ests=[];pushUndo();S.tracks[1].mute=true;changed(true)")
    pg.wait_for_function("()=>AudioLab.run('play.on && window.__mq.ests.length>0')", timeout=10000)
    pg.wait_for_timeout(5000)
    est_p = J("window.__mq.ests[0]")
    mid_p = J("{playing:play.on,todo:MPQ.todo,renders:window.__mq.renders,skips:HVO.mapSkips+HVO.mapStops,label:window.__mqLabel()}")
    ok(est_p['todo'] == 1 and est_p['st0'] == 3 and est_p['st1'] == 2 and est_p['st2'] == 2 and 'updating' in est_p['label'],
       'muting a chunk-0 track only invalidates chunk 0 (estimate at once, label updating)', est_p)
    ok(mid_p['playing'] and mid_p['renders'] == 0 and mid_p['todo'] == 1 and 'updating' in mid_p['label'],
       'task HVO: no map render while playing (5 s after the edit)', mid_p)
    R("stop()")
    pg.wait_for_function(
        "()=>AudioLab.run('!play.on && !MPQ.run && !MAP.tm && !MAP.et && MPQ.todo===0 && MAP.d.st.every(x=>x===2)')",
        timeout=30000
    )
    post_p = J("{playing:play.on,todo:MPQ.todo,all2:MAP.d.st.every(x=>x===2),renders:window.__mq.renders,label:window.__mqLabel()}")
    ok(not post_p['playing'] and post_p['todo'] == 0 and post_p['all2'] and post_p['renders'] == 1 and 'up to date' in post_p['label'],
       'after Stop the map re-measures only the affected chunk', post_p)

    # 5. Pointer drag gate (mpqHands)
    R("window.dispatchEvent(new Event('pointerup'))")
    h0 = R("mpqHands()")
    h1 = R("(()=>{window.dispatchEvent(new Event('pointerdown'));return mpqHands()})()")
    h2 = R("(()=>{window.dispatchEvent(new Event('pointerup'));return mpqHands()})()")
    ok(h0 is False and h1 is True and h2 is False,
       'mpqHands tracks pointer drag state', [h0, h1, h2])

    errs = [x for x in logs if 'AudioContext' not in x and '404' not in x]
    ok(not errs, 'no console errors', errs[:3])
    b.close()

print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
