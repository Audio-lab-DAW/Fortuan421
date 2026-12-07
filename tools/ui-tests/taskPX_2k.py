#!/usr/bin/env python3
# for: v0.904 (task API-32a; API 7 Dec: no index.html commit names API-32a, so the gate skipped this test)
# target: task PX 2k (Animations off: no 0.01 ms CSS transition per frame on canvas, .vm meters, .lcd, #bPlay, #phFlag)
"""Task PX 2k: with Animations off (glass level 'zero', body.fxstill), the per-frame updated elements
   (canvas, .vm i>b, .vm i>u, .lcd, #bPlay, #phFlag) get transition:none so they stop starting a 0.01 ms
   CSS transition every frame; meters, playhead, clock and the Play button still update as before;
   UI.pxTr=false restores the old behaviour; Animations on (glass level 'full') is unaffected.
   python3 tools/ui-tests/taskPX_2k.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))

SEL = 'canvas,.vm i>b,.vm i>u,.lcd,#bPlay,#phFlag'
READ_STYLES = r"""((keys)=>{
  const out = {};
  for (const [name, sel] of keys) {
    const el = document.querySelector(sel);
    if (!el) { out[name] = null; continue; }
    const cs = getComputedStyle(el);
    out[name] = { tp: cs.transitionProperty, td: cs.transitionDuration, ms: parseFloat(cs.transitionDuration) || 0 };
  }
  return out;
})([
  ['canvas', '#arr'],
  ['vmBar', '#hdrin .vm i>b'],
  ['vmPeak', '#hdrin .vm i>u'],
  ['lcd', '#tr .lcd:not(.loc)'],
  ['bPlay', '#bPlay'],
  ['phFlag', '#phFlag'],
  ['bStop', '#bStop']
])"""

READ_FULL = r"""((keys)=>{
  const out = {};
  for (const [name, sel] of keys) {
    const el = document.querySelector(sel);
    if (!el) { out[name] = null; continue; }
    const cs = getComputedStyle(el);
    out[name] = { tp: cs.transitionProperty, td: cs.transitionDuration };
  }
  return out;
})([
  ['canvas', '#arr'],
  ['vmBar', '#hdrin .vm i>b'],
  ['vmPeak', '#hdrin .vm i>u'],
  ['lcd', '#tr .lcd:not(.loc)'],
  ['lcdLoc', '#tr .lcd.loc'],
  ['bPlay', '#bPlay'],
  ['phFlag', '#phFlag']
])"""

TARGETS = ('canvas', 'vmBar', 'vmPeak', 'lcd', 'bPlay', 'phFlag')

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # 1. API, default class, and style rule
    ok(R("typeof pxTrSync==='function'"), 'pxTrSync is there')
    ok(R("document.body.classList.contains('pxtr')"), 'body.pxtr is on by default')
    ok(R("[...document.querySelectorAll('style')].some(s=>s.textContent.includes('body.pxtr.fxstill'))"),
       'body.pxtr.fxstill style rule is installed')

    # 2. Switch UI.pxTr + pxTrSync()
    ok(R("(()=>{UI.pxTr=false;pxTrSync();return !document.body.classList.contains('pxtr')})()"),
       'UI.pxTr=false removes body.pxtr')
    ok(R("(()=>{UI.pxTr=undefined;pxTrSync();return document.body.classList.contains('pxtr')})()"),
       'restoring UI.pxTr restores body.pxtr')

    # 3. Switch to Animations off (glass level 'zero', without fxmin) and start playback so .vm i>u exists
    st_zero = J(R, "(()=>{UI.glassChecked=1;UI.pm={on:true,st:1,user:true};document.body.classList.remove('fxmin');fxSet(fxPre('zero'));pxTrSync();UI.countIn=false;S.click=false;S.loop=true;UI.follow=true;UI.followMode='center';pos=0;V.x=0;dirty=true;start();return {lv:fxLevel(),still:document.body.classList.contains('fxstill'),min:document.body.classList.contains('fxmin'),pxtr:document.body.classList.contains('pxtr')}})()")
    ok(st_zero['lv'] == 'zero' and st_zero['still'] and not st_zero['min'] and st_zero['pxtr'],
       'glass level zero enables body.fxstill without body.fxmin', st_zero)
    pg.wait_for_function("()=>!!document.querySelector('#hdrin .vm i>u')", timeout=10000)

    # 4. Computed transitions with Animations off: PX 2k on vs off
    s_on = J(R, READ_STYLES)
    ok(all(s_on[k] and s_on[k]['tp'] == 'none' and s_on[k]['ms'] == 0 for k in TARGETS),
       'Animations off + pxtr: all 6 per-frame targets have transition:none', s_on)
    ok(s_on['bStop'] and s_on['bStop']['tp'] != 'none' and s_on['bStop']['ms'] > 0,
       'Animations off: non-target element (#bStop) still gets body.fxstill transition', s_on['bStop'])

    R("(()=>{UI.pxTr=false;pxTrSync();return 1})()")
    s_off = J(R, READ_STYLES)
    ok(all(s_off[k] and s_off[k]['tp'] != 'none' and s_off[k]['ms'] > 0 for k in TARGETS),
       'Animations off + UI.pxTr=false: all 6 targets revert to body.fxstill 0.01 ms transition', s_off)

    # 5. Live playback transitionrun count: before (UI.pxTr=false) vs after (PX 2k on)
    R("(()=>{window.__px2k={n:0,tags:{}};window.__px2kFn=e=>{const t=e.target;if(t&&t.matches&&t.matches(" + json.dumps(SEL) + ")){window.__px2k.n++;const k=t.id?('#'+t.id):t.tagName;window.__px2k.tags[k]=(window.__px2k.tags[k]||0)+1}};document.addEventListener('transitionrun',window.__px2kFn,true);return 1})()")
    pg.wait_for_timeout(120)
    R("(()=>{window.__px2k={n:0,tags:{}};return 1})()")
    pg.wait_for_timeout(1500)
    tr_off = J(R, "window.__px2k")
    ok(tr_off['n'] > 0, 'Animations off + UI.pxTr=false: playing starts CSS transitions on per-frame elements', tr_off)

    R("(()=>{UI.pxTr=undefined;pxTrSync();return 1})()")
    pg.wait_for_timeout(120)
    snap0 = J(R, "(()=>{window.__px2k={n:0,tags:{}};return {pos:curDisp(),bars:document.getElementById('posBars').textContent,time:document.getElementById('posTime').textContent}})()")
    pg.wait_for_timeout(1500)
    snap1 = J(R, "({tr:window.__px2k,on:play.on,pos:curDisp(),bars:document.getElementById('posBars').textContent,time:document.getElementById('posTime').textContent,playOn:document.getElementById('bPlay').classList.contains('on'),playShadow:document.getElementById('bPlay').style.boxShadow,playFilter:document.getElementById('bPlay').style.filter,flagHidden:document.getElementById('phFlag').hidden})")
    ok(snap1['tr']['n'] == 0, 'Animations off + PX 2k: zero CSS transitions started on per-frame elements while playing', snap1['tr'])
    ok(snap1['on'] and abs(snap1['pos'] - snap0['pos']) > 0.1 and (snap1['bars'] != snap0['bars'] or snap1['time'] != snap0['time']),
       'Animations off + PX 2k: playhead and clock advance as before', [snap0, {'pos': snap1['pos'], 'bars': snap1['bars'], 'time': snap1['time']}])
    ok(snap1['playOn'] and bool(snap1['playShadow']) and bool(snap1['playFilter']) and not snap1['flagHidden'],
       'Animations off + PX 2k: Play button glow and playhead flag still update as before',
       {'playOn': snap1['playOn'], 'hasShadow': bool(snap1['playShadow']), 'hasFilter': bool(snap1['playFilter']), 'flagHidden': snap1['flagHidden']})

    # 6. Animations on (glass level 'full'): nothing changes
    st_full = J(R, "(()=>{fxSet(fxPre('full'));pxTrSync();return {lv:fxLevel(),still:document.body.classList.contains('fxstill')}})()")
    ok(st_full['lv'] == 'full' and not st_full['still'], 'glass level full clears body.fxstill', st_full)
    f_on = J(R, READ_FULL)
    R("(()=>{UI.pxTr=false;pxTrSync();return 1})()")
    f_off = J(R, READ_FULL)
    R("(()=>{UI.pxTr=undefined;pxTrSync();return 1})()")
    ok(f_on == f_off, 'Animations on: computed transitions are identical with or without PX 2k', [f_on, f_off])
    pg.wait_for_timeout(120)
    R("(()=>{window.__px2k={n:0,tags:{}};return 1})()")
    pg.wait_for_timeout(1000)
    tr_full = J(R, "window.__px2k")
    ok(tr_full['n'] == 0, 'Animations on: zero CSS transitions started on per-frame elements while playing', tr_full)

    # Cleanup
    R("(()=>{document.removeEventListener('transitionrun',window.__px2kFn,true);stop();return 1})()")
    pg.wait_for_timeout(200)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()

print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
