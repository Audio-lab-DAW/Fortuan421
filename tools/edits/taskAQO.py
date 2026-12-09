#!/usr/bin/env python3
"""task AQO (Ilja, 9 Dec 2026): automation override and a per-lane on/off button.
1. Moving a parameter that has automation (mouse, wheel, keys, MIDI) turns that parameter's automation off, like Ableton's override.
   Recording (Write / record automation armed) is unchanged: then the move is recorded as before.
2. Each automation lane gets an on/off (power) button left of its hide (X) button. Off lanes are kept but not played:
   parameter lanes (S.pauto) via S.pautoOff[id]; clip envelope lanes (vol, pan, cut, res) via every clip's envOff[k] (already read by clipChain).
Every playback reader of S.pauto skips off lanes: paApply (web and 421Thalamus paths), mxPaPlan (export), ltRaPa (render ahead), nbAutoList (engine).
Run: python3 tools/edits/taskAQO.py [index.html] [native/bridge/page-nb.js]   (idempotent)"""
import sys, re

P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
NB = sys.argv[2] if len(sys.argv) > 2 else 'native/bridge/page-nb.js'
s = open(P, encoding='utf-8').read()

def rep(src, old, new, name, count=1):
    if new in src:
        return src
    n = src.count(old)
    if n != count:
        sys.exit(f'anchor {name}: found {n}, want {count}')
    return src.replace(old, new)

# --- helpers, next to paRec ---
HELP = r'''/* task AQO: automation override + lane on/off. aqoOff(id): the parameter lane is switched off (kept, not played). */
var AQO={g:-1e9,S:null,tst:new Map()};
function aqoOff(id){const o=S.pautoOff;return!!(o&&o[id])}
function aqoSet(id,off){if(off){S.pautoOff=S.pautoOff||{};S.pautoOff[id]=1}else if(S.pautoOff){delete S.pautoOff[id];if(!Object.keys(S.pautoOff).length)delete S.pautoOff}}
/* a real hand on a control in the last 1.5 s: pointer down or dragging, wheel, a key without Cmd/Ctrl, a MIDI message */
function aqoUser(now){return now-AQO.g<1500}
for(const ev of['pointerdown','wheel'])document.addEventListener(ev,()=>{AQO.g=performance.now()},true);
document.addEventListener('pointermove',e=>{if(e.buttons)AQO.g=performance.now()},true);
document.addEventListener('keydown',e=>{if(!e.metaKey&&!e.ctrlKey)AQO.g=performance.now()},true);
/* the user moved an automated parameter: its automation goes off, the value stays where they put it */
/* repaint only the lane headers (a full renderHeaders in the middle of a fader drag would drop the drag) */
function aqoPaint(k){for(const l of document.querySelectorAll('.lhd')){if(l.dataset.ek!==k)continue;const t=S.tracks.find(q=>q.id===l.dataset.id);if(!t)continue;const off=aqoLaneOff(t,k),b=l.querySelector('[data-la=on]');l.classList.toggle('aqof',off);if(b){b.classList.toggle('off',off);b.title=off?'Automation off: this lane is kept but not played. Click to turn it on.':'Automation on. Click to turn this lane off (kept, not played).'}}}
function aqoOverride(id){aqoSet(id,true);dirty=true;try{aqoPaint('p:'+id)}catch(e){}try{changed(false)}catch(e){}
  const now=performance.now(),l=AQO.tst.get(id)||0;if(now-l>4000){AQO.tst.set(id,now);toast(paLabel(id)+': automation off because you moved it. Turn it back on with the power button on its lane.')}}
/* clip envelope lanes: off when every clip that has points for k has it switched off (no points yet: when every clip has) */
function aqoEnvOff(t,k){const C=t.clips||[];let any=false;for(const c of C){const p=c.env&&c.env[k];if(!p||!p.length)continue;any=true;if(!(c.envOff&&c.envOff[k]))return false}return any||(C.length>0&&C.every(c=>c.envOff&&c.envOff[k]))}
function aqoLaneOff(t,k){return /^p:/.test(k)?aqoOff(k.slice(2)):aqoEnvOff(t,k)}
function aqoBtn(t,k){if(/^tk:/.test(k))return'';const off=aqoLaneOff(t,k);
  return`<button data-la="on" class="lon${off?' off':''}" title="${off?'Automation off: this lane is kept but not played. Click to turn it on.':'Automation on. Click to turn this lane off (kept, not played).'}"><svg viewBox="0 0 16 16"><path d="M5.2 4.3a5 5 0 1 0 5.6 0" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"/><path d="M8 2.2v5.4" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"/></svg></button>`}
function aqoToggle(t,k){pushUndo();let off;
  if(/^p:/.test(k)){const id=k.slice(2);off=!aqoOff(id);aqoSet(id,off);if(!off)AQO.tst.delete(id)}
  else{off=!aqoEnvOff(t,k);for(const c of t.clips||[]){c.envOff=c.envOff||{};if(off)c.envOff[k]=true;else delete c.envOff[k]}}
  dirty=true;renderHeaders();changed(!/^p:/.test(k));toast((laneInfo(k).name||'Automation')+(off?': automation off':': automation on'))}
'''
s = rep(s, 'function paRec(id,n,now){', HELP + 'function paRec(id,n,now){', 'paRec')

# --- override detection in the scanner (pmScan is the one paTick uses; paScan kept in step) ---
SCAN_OLD = "    if(paArmed(e.owner))paRec(e.id,n,now)}\n  return E}"
SCAN_NEW = "    if(paArmed(e.owner))paRec(e.id,n,now);else if(!d&&aqoUser(now)&&S.pauto&&S.pauto[e.id]&&S.pauto[e.id].length&&!aqoOff(e.id))aqoOverride(e.id)}\n  return E}"
# pmScan: has d (structure changed this tick: skip, a rebuilt device is not a hand on a knob)
i = s.find('function pmScan(now){')
j = s.find(SCAN_OLD, i)
if 'aqoOverride(e.id)}\n  return E}' not in s[i:i+2000]:
    if j < 0 or j - i > 2000: sys.exit('anchor pmScan')
    s = s[:j] + SCAN_NEW + s[j+len(SCAN_OLD):]
# a new project / an undo (S replaced): forget the last values, so nothing reads as a move
s = rep(s, "function pmScan(now){const P=PM1,d=pmSig();",
        "function pmScan(now){const P=PM1;if(AQO.S!==S){AQO.S=S;PALAST.clear()}const d=pmSig();", 'pmScan head')

# --- playback readers skip off lanes ---
s = rep(s, "  for(const e of E){const pts=S.pauto[e.id];if(!pts||!pts.length)continue;\n    const s=PASESS.get(e.id);if(s&&now-s.t<350)continue;\n    if(e.owner&&e.owner.read===false)continue;",
        "  for(const e of E){const pts=S.pauto[e.id];if(!pts||!pts.length||aqoOff(e.id))continue;\n    const s=PASESS.get(e.id);if(s&&now-s.t<350)continue;\n    if(e.owner&&e.owner.read===false)continue;", 'paApply x2', count=2)
s = rep(s, "function mxPaPlan(oc,b0,NN,FXN,mst,fast){const A=S.pauto;if(!A)return 0;const ids=Object.keys(A).filter(k=>A[k]&&A[k].length);",
        "function mxPaPlan(oc,b0,NN,FXN,mst,fast){const A=S.pauto;if(!A)return 0;const ids=Object.keys(A).filter(k=>A[k]&&A[k].length&&!aqoOff(k));", 'mxPaPlan')
s = rep(s, "function ltRaPa(t){const A=S.pauto,ids=[];if(!A)return ids;for(const id in A){if(!A[id]||!A[id].length||/^t:[^:]+:(vol|pan)$/.test(id))continue;",
        "function ltRaPa(t){const A=S.pauto,ids=[];if(!A)return ids;for(const id in A){if(!A[id]||!A[id].length||aqoOff(id)||/^t:[^:]+:(vol|pan)$/.test(id))continue;", 'ltRaPa')
NBL_OLD = "  for(const id in pa){const P=pa[id];if(!P||!P.length)continue;const sp=id.split(':'),e=PAREG.get(id);let o=null;"
NBL_NEW = "  for(const id in pa){const P=pa[id];if(!P||!P.length||(typeof aqoOff==='function'&&aqoOff(id)))continue;const sp=id.split(':'),e=PAREG.get(id);let o=null;"
NBS_OLD = "pre=JSON.stringify(S.pauto||{})+'|'+NBP.skLite"
NBS_NEW = "pre=JSON.stringify(S.pauto||{})+'|'+JSON.stringify(S.pautoOff||{})+'|'+NBP.skLite"
s = rep(s, NBL_OLD, NBL_NEW, 'nbAutoList')
s = rep(s, NBS_OLD, NBS_NEW, 'nbAutoSync')
s = rep(s, "function npRkOutLanes(){const out=[],pa=S.pauto||{},M=65;\n  for(const t of S.tracks){const fl=(t.fx||[]).filter(f=>f&&f.on!==false&&f.type);fl.forEach((f,i)=>{if(f.type!==FTR33.TYPE)return;const P=pa['f:'+t.id+':'+f.id+':out'];if(!P||!P.length)return;",
        "function npRkOutLanes(){const out=[],pa=S.pauto||{},M=65;\n  for(const t of S.tracks){const fl=(t.fx||[]).filter(f=>f&&f.on!==false&&f.type);fl.forEach((f,i)=>{if(f.type!==FTR33.TYPE)return;const P=pa['f:'+t.id+':'+f.id+':out'];if(!P||!P.length||aqoOff('f:'+t.id+':'+f.id+':out'))return;", 'npRkOutLanes')
s = rep(s, "for(let m=1;m<=FTR33B.N;m++){const P=pa['f:'+t.id+':'+f.id+':m'+m];if(!P||!P.length)continue;",
        "for(let m=1;m<=FTR33B.N;m++){const P=pa['f:'+t.id+':'+f.id+':m'+m];if(!P||!P.length||aqoOff('f:'+t.id+':'+f.id+':m'+m))continue;", 'ftF33NbMacLanes')

# --- MIDI counts as a hand on a control ---
s = rep(s, "function ctlIn(d,type,ch,num,raw){const dn=d?d.name:'*';", "function ctlIn(d,type,ch,num,raw){AQO.g=performance.now();const dn=d?d.name:'*';", 'ctlIn')
s = rep(s, "function p1bCc(d,n,v){const b=p1b(d),C=P1B.CC,on=v>0;", "function p1bCc(d,n,v){AQO.g=performance.now();const b=p1b(d),C=P1B.CC,on=v>0;", 'p1bCc')

# --- lane header: the button, left of X; click ---
s = rep(s, '<button data-la="x" title="Hide lane">✕</button>', '${aqoBtn(t,k)}<button data-la="x" title="Hide lane">✕</button>', 'lane button')
s = rep(s, '<div class="lhd" data-id="${t.id}" data-ek="${k}" style=', '<div class="lhd${aqoLaneOff(t,k)?\' aqof\':\'\'}" data-id="${t.id}" data-ek="${k}" style=', 'lane class')
s = rep(s, "if(e.target.closest('.evd')){dsAutoPick(k);return}if(la==='w'){", "if(e.target.closest('.evd')){dsAutoPick(k);return}if(la==='on'){aqoToggle(t,k);return}if(la==='w'){", 'lane click')
s = rep(s, "['track.lane.hide','.lhd [data-la=x]','lane Hide button'],", "['track.lane.onoff','.lhd [data-la=on]','lane automation on/off button'],['track.lane.hide','.lhd [data-la=x]','lane Hide button'],", 'ui id')
CSS = ".lhd .lw.on{background:#ff4d4d;color:#fff;border-color:#ff4d4d}"
s = rep(s, CSS, CSS + ".lhd .lon{color:var(--ec)}.lhd .lon.off{color:#7d818c;opacity:.75}.lhd.aqof b,.lhd.aqof .evi{opacity:.5}", 'css')

# --- drawing: an off parameter lane is grey, like an off clip envelope ---
s = rep(s, "if(k.startsWith('p:')){const id=k.slice(2),e=PAREG.get(id);return{name:paLabel(id),col:dsAutoCol(k),ic:paIc(),def:e?e.spec.n(e.get()):.5,pts:(S.pauto||{})[id]||[],id}}",
        "if(k.startsWith('p:')){const id=k.slice(2),e=PAREG.get(id);return{name:paLabel(id),col:dsAutoCol(k),ic:paIc(),def:e?e.spec.n(e.get()):.5,pts:(S.pauto||{})[id]||[],id,off:aqoOff(id)}}", 'laneInfo')
s = rep(s, "function paDrawLane(g,w,top,vy,LI,col){const pts=LI.pts,",
        "function paDrawLane(g,w,top,vy,LI,col){if(LI.off)col='#8a8d96';const pts=LI.pts,", 'paDrawLane')
s = rep(s, "  if(pts.length){g.lineTo(w,top+LH);g.lineTo(X0,top+LH);g.closePath();g.fillStyle=col+'1c';g.fill()}\n  g.fillStyle=col;const lfD=lfAutoDot();",
        "  if(pts.length&&!LI.off){g.lineTo(w,top+LH);g.lineTo(X0,top+LH);g.closePath();g.fillStyle=col+'1c';g.fill()}\n  g.fillStyle=col;const lfD=lfAutoDot();", 'paDrawLane fill')
s = rep(s, "if(LI.id){if(LI.pts.length)uvXLine(ex,uvXPoly(LI.pts,LI.def,0,end),yf,col,1,lw,top+LH,.11)}",
        "if(LI.id){if(LI.pts.length)uvXLine(ex,uvXPoly(LI.pts,LI.def,0,end),yf,col,LI.off?.35:1,lw,top+LH,LI.off?.04:.11)}", 'uvx lane')
s = rep(s, "  if(S.pauto)for(const id in S.pauto){const p=S.pauto[id];if(p&&p.length){m(p.length);m(p[p.length-1].v*4096+p[p.length-1].b*64)}}return h}",
        "  if(S.pauto)for(const id in S.pauto){const p=S.pauto[id];if(p&&p.length){m(p.length);m(p[p.length-1].v*4096+p[p.length-1].b*64);m(aqoOff(id)?7:3)}}\n  for(const t of S.tracks)for(const c of t.clips)if(c.envOff)for(const k in c.envOff)m(c.envOff[k]?11:5);return h}", 'uvXQuick')
# the clip overlays (lanes closed) leave off lanes out, as they do off clip envelopes
s = rep(s, "const p=S.pauto[id];if(!p||!p.length)continue;let o=null;try{o=paOwner(id)}catch(e){}if(o===t)ids.push(id)}t._dsAo={n:FRN,ids};return ids}",
        "const p=S.pauto[id];if(!p||!p.length||aqoOff(id))continue;let o=null;try{o=paOwner(id)}catch(e){}if(o===t)ids.push(id)}t._dsAo={n:FRN,ids};return ids}", 'dsAutoIds')

open(P, 'w', encoding='utf-8').write(s)

nb = open(NB, encoding='utf-8').read()
nb = rep(nb, NBL_OLD, NBL_NEW, 'page-nb nbAutoList')
nb = rep(nb, NBS_OLD, NBS_NEW, 'page-nb nbAutoSync')
open(NB, 'w', encoding='utf-8').write(nb)
print('task AQO applied')
