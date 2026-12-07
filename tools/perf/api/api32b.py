#!/usr/bin/env python3
"""Task API 32b (speed, PX 2k follow-up): census of every CSS transition STARTED while playing (any element, and its ::before/::after),
   with Animations off (glass level 'zero', body.fxstill) and with full effects, mixer open, 10 s each after 8 s. A transition started every frame
   on something that changes every frame costs a style pass for nothing (a 0.01 ms one is never seen).
   python3 tools/perf/api/api32b.py [--devices] [--settings] [--light] [--roll] [--idle]
   --light: Light theme; --roll: the piano roll open on the first MIDI clip; --idle: stopped (nothing should start at all)."""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
src = open(os.path.join(ROOT, 'tools', 'ui-tests', 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
ARGV0 = list(sys.argv)
sys.argv = [sys.argv[0], os.path.join(ROOT, 'index.html'), '/tmp']
__file__ = os.path.join(ROOT, 'tools', 'ui-tests', 'taskFT_F25a.py')
exec(compile(head, 'taskFT_F25a_head', 'exec'))
SPY = r"""(()=>{window.__T={};window.__Tf=e=>{const t=e.target;let k=t.id?'#'+t.id:(t.tagName||'?').toLowerCase()+(t.className&&typeof t.className=='string'?'.'+t.className.trim().split(/\s+/).slice(0,2).join('.'):'');
 const p=t.parentElement;if(p&&!t.id)k=(p.id?'#'+p.id:(p.className&&typeof p.className=='string'?'.'+p.className.trim().split(/\s+/)[0]:p.tagName.toLowerCase()))+'>'+k;{const a=t.closest&&t.closest('[id]');if(a&&a!==t)k=a.id+' '+(a.className&&typeof a.className=='string'?a.className.split(' ')[0]:'')+' :: '+k}k+=(e.pseudoElement||'')+' '+e.propertyName;window.__T[k]=(window.__T[k]||0)+1};
 document.addEventListener('transitionrun',window.__Tf,true);return 1})()"""
def run(R, pg, lv):
    R("(()=>{UI.glassChecked=1;UI.pm={on:true,st:1,user:true};document.body.classList.remove('fxmin');fxSet(fxPre('" + lv + "'));pxTrSync();UI.countIn=false;S.click=false;S.loop=true;UI.follow=true;UI.followMode='center';pos=0;V.x=0;dirty=true;try{const w=document.getElementById('mixWin');if(!w||w.hidden)openMixer()}catch(e){}if(window.__DEV){try{const b=document.getElementById('fxHide');if(b&&b.getAttribute('aria-expanded')!=='true')b.click();const t=S.tracks.filter(t=>t.kind!=='group').sort((a,b)=>(b.fx||[]).length-(a.fx||[]).length)[0];if(t)selTrack(t.id)}catch(e){}}if(window.__SET){try{openSettings('general')}catch(e){}}if(window.__ROLL){try{const t=S.tracks.find(t=>(t.clips||[]).some(c=>c.notes&&c.notes.length));if(t)openPR(t,t.clips.find(c=>c.notes&&c.notes.length))}catch(e){}}if(window.__IDLE){if(play.on)stop()}else if(!play.on)start();return 1})()")
    pg.wait_for_timeout(8000); R("(()=>{window.__T={};window.__F0=FRN;return 1})()"); pg.wait_for_timeout(10000)
    r = json.loads(R("JSON.stringify({T:window.__T,f:FRN-window.__F0})"))
    print('== %s: %d frames, %d transitions started' % (lv, r['f'], sum(r['T'].values())))
    for k, v in sorted(r['T'].items(), key=lambda kv: -kv[1])[:20]: print('%6d  %s' % (v, k))
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R(SPY)
    if '--devices' in ARGV0: R('(()=>{window.__DEV=1;return 1})()')
    if '--settings' in ARGV0: R('(()=>{window.__SET=1;return 1})()')
    if '--roll' in ARGV0: R('(()=>{window.__ROLL=1;return 1})()')
    if '--idle' in ARGV0: R('(()=>{window.__IDLE=1;return 1})()')
    if '--light' in ARGV0: R("lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"); pg.wait_for_timeout(700)
    for lv in ('zero', 'full'): run(R, pg, lv)
    b.close()
