#!/usr/bin/env python3
"""Task LNV (9 Dec 2026): one value, every view, at once. Re-run on a fresh index.html after git pull --rebase."""
import sys
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(P, encoding='utf-8').read()
if 'task LNV' in s:
    print('already applied'); sys.exit(0)
ANCHOR = "/* v0.931 (task MACM, 8 Dec 2026): plug in a MIDI device and go."
assert s.count(ANCHOR) == 1, 'anchor'
BLOCK = r"""/* ===== task LNV (9 Dec 2026, the user: "anything that you move on the Ableton Push needs to be seamlessly linked"): one value, every view, at once.
   The master volume has three controls (transport 'ms', the tracks view's master row 'hp:master', the Mixer's 'mx:master'); the Push's
   master knob and a learned MIDI control set 'ms', which repainted only itself: the tracks view never followed, and the Mixer caught up
   only through its slow read-out pass (ltMxCtl, every 16th frame, about 0.27 s). Same for the Mixer's dB numbers under the faders.
   Now every control's setter repaints its linked controls in the same call: master <-> master, a track's volume/pan in the tracks view
   <-> the Mixer <-> the device strip, whoever moved it (mouse, Push, MIDI learn, wheel). ===== */
const LNV={M:['ms','hp:master','mx:master'],n:0};
function lnvSibs(id){if(LNV.M.includes(id))return LNV.M.filter(x=>x!==id);let m;
  if((m=/^hd:(.+)$/.exec(id))&&m[1]!=='lfz')return['mx:'+m[1]+':vol'].concat(m[1]===selT?['fx:vol']:[]);
  if((m=/^hp:(.+)$/.exec(id))&&m[1]!=='master')return['mx:'+m[1]+':pan'].concat(m[1]===selT?['fx:pan']:[]);
  if((m=/^mx:(.+):(vol|pan)$/.exec(id)))return[(m[2]==='vol'?'hd:':'hp:')+m[1]].concat(m[1]===selT?['fx:'+m[2]]:[]);
  if((id==='fx:vol'||id==='fx:pan')&&selT&&selT!=='__m'&&!IBCTX)return[(id==='fx:vol'?'hd:':'hp:')+selT,'mx:'+selT+':'+id.slice(3)];
  return null}
/* the Mixer's dB number under a fader */
function lnvNum(id){let k=null,txt;if(LNV.M.includes(id)){k='master';txt=SPEC_MASTER.f(S.master)}else{const m=/^(?:hd:(.+)|mx:(.+):vol|fx:vol)$/.exec(id);if(!m)return;const tid=m[1]||m[2]||selT,t=tid&&trkById(tid);if(!t)return;k=tid;txt=SPEC_VOL.f(t.vol)}
  const w=document.getElementById('mixWin');if(!w||w.hidden)return;const o=w.querySelector(`output[data-o="${CSS.escape(k)}"]`);if(o&&o.textContent!==txt)o.textContent=txt}
function lnvPaint(id){const sb=lnvSibs(id);if(!sb)return;LNV.n++;for(const x of sb)try{paintSel(x)}catch(e){}try{lnvNum(id)}catch(e){}}
function lnvWrap(id){const C=CT.get(id);if(!C||C._lnv)return;const s0=C.set;C._lnv=1;C.set=function(v){const r=s0.apply(this,arguments);lnvPaint(id);return r}}
{const _c=ctl;ctl=function(kind,id){const r=_c.apply(this,arguments);try{lnvWrap(id)}catch(e){}return r}}
try{for(const id of CT.keys())lnvWrap(id)}catch(e){console.error('Fortuan 4:2:1 linked controls',e)}
/* ctlPaintId (every Push knob tick and learned MIDI move) looked for pinned-window copies with an ends-with selector over the whole page
   (11 000 elements with Fractals open: about 0.7 ms a tick). Pinned copies only live in pinned windows, so look there only. */
{const _p=ctlPaintId;ctlPaintId=function(id,from){if(typeof PIN==='undefined'||!PIN||!PIN.wins||typeof PIN.wins.values!=='function')return _p.apply(this,arguments);
  CTL.mv=from||null;try{const q=CSS.escape(id);for(const el of document.querySelectorAll(`[data-c="${q}"]`))paintCtl(el);
    if(PIN.wins.size)for(const w of PIN.wins.values())if(w&&w.isConnected)for(const el of w.querySelectorAll(`[data-c^="pn:"][data-c$=":${q}"]`))paintCtl(el)}finally{CTL.mv=null}
  if(from){const ms=ctlIndex().byT.get(id);if(ms)for(const m of ms)if(m!==from)ctlFbQ(m);const r=CTL.rt.get(from);if(r&&from.fb!==false)CTL.sent.set(from.id,ctlOutVal(from))}}}
/* ===== end of task LNV ===== */
"""
s = s.replace(ANCHOR, BLOCK + ANCHOR, 1)
open(P, 'w', encoding='utf-8').write(s)
print('applied')
