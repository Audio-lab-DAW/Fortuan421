#!/usr/bin/env python3
"""task TGV: a group's (map's) volume is relative: its fader shows the loudest track in it, moving it moves every track in it by the same dB,
   the group bus stays at 0 dB. Also: the frame around a group is measured from the header rows (no drift when sizes change) and drawn thinner.
   python3 tools/edits/tgf/tgv_apply.py [index.html]"""
import sys, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
if 'task TGV' in s: print('already applied'); sys.exit(0)
def rep(a, b, n=1):
    global s
    c = s.count(a); assert c == n, (a[:60], c); s = s.replace(a, b)
# audio: a relative group's bus plays at 0 dB (its fader moves its tracks instead)
rep("t.vol*ftXfG(t)*ftF27G(t)", "tgBusV(t)*ftXfG(t)*ftF27G(t)")
rep("vol.gain.value=_aud?t.vol*ftF27G(t)", "vol.gain.value=_aud?tgBusV(t)*ftF27G(t)")
rep("vol.gain.value=t.vol*ftF27G(t)", "vol.gain.value=tgBusV(t)*ftF27G(t)", 2)
rep("ag*=gp.vol", "ag*=tgBusV(gp)")
rep("vol:aud?(+t.vol||0):0", "vol:aud?(+tgBusV(t)||0):0")
# new groups start at 0 dB
rep("g={id:rid(),kind:'group',name:'Group '+n,color:list[0].color,vol:.8,", "g={id:rid(),kind:'group',name:'Group '+n,color:list[0].color,vol:1,rel:1,")
rep("t={id:rid(),kind:'group',name,color:col,vol:.8,", "t={id:rid(),kind:'group',name,color:col,vol:1,rel:1,")
# install the relative volume on groups as the rows are laid out
rep("function layoutRows(){LH=uvLaneH();let y=0;HIDT=new WeakSet();const G=TG;", "function layoutRows(){LH=uvLaneH();let y=0;HIDT=new WeakSet();const G=TG;if(G)tgVolInstall();")
# frame measured from the header rows themselves
i = s.index("function tgBrackets(){"); e = "  for(;n<L.length;n++)L[n].remove()}"; j = s.index(e, i) + len(e)
s = s[:i] + r"""function tgBrackets(){if(typeof hdrin==='undefined'||!hdrin)return;const L=[...hdrin.querySelectorAll(':scope>.tgbr')],E=new Map();
  for(const el of hdrin.children){const id=el.dataset&&el.dataset.id;if(!id||!(el.classList.contains('hdr')||el.classList.contains('lhd')))continue;if(!E.has(id))E.set(id,[]);E.get(id).push(el)}
  const bot=t=>{let b=-1;for(const el of E.get(t.id)||[])if(el.offsetHeight>0)b=Math.max(b,el.offsetTop+el.offsetHeight+(TGO.get(t)||0));return b},dr=TG.drag&&TG.drag.ids;let n=0;
  /* task TGV: measured from the rows on screen, so it never drifts from them when heights or sizes change */
  for(const g of S.tracks){if(g.kind!=='group')continue;const gh=(E.get(g.id)||[])[0];if(!gh||gh.offsetHeight<=0)continue;const hb=bot(g);let b=hb;
    for(const m of grpMembers(g,true)){if(dr&&dr.has(m.id)&&!dr.has(g.id))continue;b=Math.max(b,bot(m))}if(b-hb<=1)continue;
    let x=L[n++];if(!x){x=document.createElement('i');x.className='tgbr';x.setAttribute('aria-hidden','true');hdrin.appendChild(x)}
    const l=gh.offsetLeft,css=`top:${hb.toFixed(2)}px;height:${(b-hb).toFixed(2)}px;left:${l}px;width:calc(100% - ${l}px);--gc:${g.color}`;if(x._css!==css){x.style.cssText=css;x._css=css}}
  for(;n<L.length;n++)L[n].remove()}
if(typeof ResizeObserver!=='undefined'&&typeof hdrin!=='undefined'&&hdrin)new ResizeObserver(()=>{try{tgBrackets()}catch(e){}}).observe(hdrin);
/* ====== task TGV: a group's volume is relative (Ilja, 10 Dec): its fader shows the loudest track in it; moving it moves every track's fader
   by the same dB, so their balance stays and you see them move together. The group bus itself plays at 0 dB (no second change). ====== */
const TGVMAX=Math.pow(10,6/20),TGVI=new WeakSet();
function tgBusV(t){return t&&t.kind==='group'&&t.rel?1:(t?t.vol:1)}
function tgVolOf(g){let m=0;for(const x of grpMembers(g,false)){const v=+x.vol||0;if(v>m)m=v}return m>1e-4?m:(grpMembers(g,false).length?0:(g._v!=null?g._v:1))}
function tgVolSet(g,v){v=Math.max(0,+v||0);const ms=grpMembers(g,false);if(!ms.length){g._v=v;return}const cur=tgVolOf(g);
  if(cur<=1e-4){if(v>1e-4){const R=g._rat||{};for(const x of ms)x.vol=Math.min(TGVMAX,v*(R[x.id]!=null?R[x.id]:1));delete g._rat}tgVolPaint(g);return}
  let r=v/cur;if(cur*r>TGVMAX)r=TGVMAX/cur;
  if(cur*r<=1e-4){const R={};for(const x of ms)R[x.id]=(+x.vol||0)/cur;g._rat=R;for(const x of ms)x.vol=0}/* down to silence: the balance is kept for the way back */
  else for(const x of ms){const nv=(+x.vol||0)*r;x.vol=nv<=1e-4?0:Math.min(TGVMAX,nv)}
  tgVolPaint(g)}
function tgVolInstall(){for(const t of S.tracks){if(t.kind!=='group'||TGVI.has(t))continue;TGVI.add(t);const k=+t.vol;
    if(!t.rel){if(isFinite(k)&&k>=0&&Math.abs(k-1)>1e-6)for(const x of grpMembers(t,false))x.vol=Math.min(TGVMAX,(+x.vol||0)*k);t.rel=1}/* an older group's own level moves into its tracks once: it sounds the same */
    delete t.vol;Object.defineProperty(t,'vol',{get(){return tgVolOf(this)},set(v){tgVolSet(this,v)},enumerable:true,configurable:true})}}
let TGVP=0;const TGVQ=new Set();
function tgVolPaint(g){for(const m of grpMembers(g,true))TGVQ.add(m.id);if(TGVP)return;TGVP=requestAnimationFrame(()=>{TGVP=0;const ids=[...TGVQ];TGVQ.clear();
  for(const id of ids){try{paintSel('hd:'+id);paintSel('mx:'+id+':vol')}catch(e){}}if(ids.includes(selT))try{paintSel('fx:vol')}catch(e){}dirty=true})}""" + s[j:]
# thinner frame lines
rep("border-left:3px solid var(--gc);border-bottom:2px solid color-mix(in srgb,var(--gc) 80%,transparent)", "border-left:1px solid var(--gc);border-bottom:1px solid color-mix(in srgb,var(--gc) 85%,transparent)")
rep("box-shadow:inset 3px 0 0 var(--c),inset 0 2px 0 var(--c)!important}", "box-shadow:inset 1px 0 0 var(--c),inset 0 1px 0 var(--c)!important}")
rep("box-shadow:inset 3px 0 0 var(--c),inset 0 2px 0 var(--c),inset 0 -2px 0 color-mix(in srgb,var(--c) 75%,transparent),0 3px 0 -1px color-mix(in srgb,var(--c) 35%,transparent)!important}", "box-shadow:inset 1px 0 0 var(--c),inset 0 1px 0 var(--c),inset 0 -1px 0 color-mix(in srgb,var(--c) 75%,transparent)!important}")
rep("g.roundRect(x,y0+3,3,Math.max(3,y1-y0-6),1.5);else g.rect(x,y0+3,3,", "g.roundRect(x,y0+3,1.5,Math.max(3,y1-y0-6),.75);else g.rect(x,y0+3,1.5,")
open(F, 'w', encoding='utf-8').write(s); print('applied')
