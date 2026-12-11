#!/usr/bin/env python3
"""Task GSN (11 Dec 2026): global snap dropdown in the top bar next to the Time Machine.
Re-runnable on a fresh index.html: python3 tools/edits/gsn_global_snap.py index.html"""
import sys,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task GSN' in s: print('already applied');sys.exit(0)
def rep(old,new,cnt=1):
    global s
    n=s.count(old)
    if n!=cnt: raise SystemExit('anchor count %d (want %d): %s'%(n,cnt,old[:90]))
    s=s.replace(old,new)

# 1. one snap function for the whole arrangement (lane B's stSnapA hands over to gsnSnap)
rep("function stSnapA(v){const m=UI.arSnap;if(m==='off')return v;",
    "function stSnapA(v){return gsnSnap(v)/* task GSN: one snap for every arrangement drag (top bar menu) */}\nfunction stSnapAOld(v){const m=UI.arSnap;if(m==='off')return v;")

# 2. clip move: relative snap + magnetic clip edges for the start AND the end; resize snaps the end position
rep("if(ad.k==='move'){c.start=Math.max(0,snapA(ad.s0+d,e.altKey));",
    "if(ad.k==='move'){c.start=Math.max(0,gsnMove(ad.s0,d,c.len,e.altKey))/* task GSN */;")
rep("else if(ad.k==='res'){let l=Math.max(.25,snapA(ad.l0+d,e.altKey)||.25);",
    "else if(ad.k==='res'){let l=Math.max(.25,(e.altKey?ad.l0+d:snapA(c.start+ad.l0+d,false)-c.start)||.25)/* task GSN: the end lands on the grid */;")

# 3. envelope block drags follow the same setting (was their own min(4, uvGridStep()))
rep("free=!!(e&&e.shiftKey),st=free?.05:Math.min(4,uvGridStep()),db=free?raw:Math.round(raw/st)*st;",
    "free=!!(e&&(e.shiftKey||e.altKey)),db=gsnDelta(raw,free,E.b0)/* task GSN */;")
rep("free=!!(e&&e.shiftKey),st=free?.05:Math.min(4,uvGridStep());let db=free?raw:Math.round(raw/st)*st;",
    "free=!!(e&&(e.shiftKey||e.altKey));let db=gsnDelta(raw,free,E.b0)/* task GSN */;")

# 3b. range block moves snap their distance (relative), not a position
rep("if(ad.k==='block'){const b=V.x+(x-X0)/V.ppb,dB=snapA(b-ad.b0,e.altKey);",
    "if(ad.k==='block'){const b=V.x+(x-X0)/V.ppb,dB=gsnDelta(b-ad.b0,e.altKey,ad.b0)/* task GSN */;")

# 4. the feature block, after lane C's snap menu
BLOCK=r"""
/* v1.184 (task GSN, Ilja 11 Dec): global snap in the top bar, right of the Time Machine. One setting (UI.arSnap, the same one as Settings > Editing > Snap and the
   ruler's right-click menu) drives every arrangement drag: clip move/resize, loop and section edges, the playhead, automation dots, envelope blocks, tempo points.
   Like other DAWs: on/off (remembers the last value, UI.arSnapLast), adaptive grid (follows the zoom), 8/4/2/1 bars, 1/2 bar, beat (1/4) down to 1/32, triplets,
   "Snap to clip edges" (magnetic, UI.arSnapEv, Cubase/Studio One "events") and "Relative" (clips keep their offset from the grid, UI.arSnapRel, Logic/Cubase).
   Alt while dragging places freely (Shift too for envelope blocks). CPU: a plain button, nothing runs until it is clicked; the edge list is built once per drag. */
const GSN={px:8,list:[['auto','Adaptive grid','Grid','Follows the zoom: the finest lines you see'],['bar8','8 bars','8 bars'],['bar4','4 bars','4 bars'],['bar2','2 bars','2 bars'],['bar','1 bar','1 bar'],['halfbar','1/2 bar','1/2 bar'],
 ['beat','Beat (1/4)','1/4'],['half','1/8','1/8'],['quarter','1/16','1/16'],['eighth','1/32','1/32'],['t4','1/4 triplet','1/4T'],['third','1/8 triplet','1/8T'],['sixth','1/16 triplet','1/16T'],['off','Off: place freely','Off']],
 bars:{bar8:8,bar4:4,bar2:2,bar:1,halfbar:.5},q:{beat:1,half:.5,quarter:.25,eighth:.125,t4:2/3,third:1/3,sixth:1/6},E:null,ad:0};
function gsnCur(){return UI.arSnap||'auto'}
function gsnOn(){return gsnCur()!=='off'}
/* the grid alone (no magnet): bars follow the time signature (barPos), the rest counts beats from 0 */
function gsnGrid(v,m){m=m||gsnCur();if(m==='off')return v;const n=GSN.bars[m];
  if(n){const g=barPos(Math.max(0,v)),st=g.len*n,base=g.sig.b;return base+Math.round((v-base)/st)*st}
  const q=m==='auto'?dsA1Snap():GSN.q[m]||1;return Math.round(v/q)*q}
/* the step a moved thing jumps by (relative moves, envelope blocks) */
function gsnStep(at){const m=gsnCur();if(m==='off')return 0;const n=GSN.bars[m];if(n)return barPos(Math.max(0,at||0)).len*n;return m==='auto'?dsA1Snap():GSN.q[m]||1}
/* magnetic edges: the other clips' starts and ends and the loop edges, built once per drag (the moved clips are left out) */
function gsnEdges(){const k=typeof ad!=='undefined'?ad:null;if(GSN.E&&k&&GSN.ad===k)return GSN.E;const L=[],skip=new Set(SELCS);if(selC)skip.add(selC);if(k&&k.c)skip.add(k.c.id);if(k&&k.items)for(const i of k.items)if(i.c)skip.add(i.c.id);
  for(const t of S.tracks)for(const c of t.clips||[]){if(skip.has(c.id))continue;L.push(c.start,c.start+c.len)}
  const R=S.loopRange;if(R&&!(k&&(k.k==='loopmv'||k.k==='ruler')))L.push(R.a,R.b);GSN.E=L;GSN.ad=k;return L}
function gsnMag(v){if(!UI.arSnapEv||!gsnOn())return null;const L=gsnEdges(),lim=GSN.px/Math.max(1e-6,V.ppb);let best=null,bd=lim;for(const x of L){const d=Math.abs(x-v);if(d<bd){bd=d;best=x}}return best}
function gsnSnap(v){const g=gsnGrid(v),m=gsnMag(v);return m==null?g:m}
/* a clip move: grid (or relative to where the clip was), then its start or end sticks to a nearby clip edge */
function gsnMove(s0,d,len,alt){const raw=s0+d;if(alt||!gsnOn())return raw;let s=UI.arSnapRel?s0+gsnDelta(d,false,s0):gsnGrid(raw);
  if(UI.arSnapEv){const a=gsnMag(raw),b=gsnMag(raw+len);if(a!=null&&(b==null||Math.abs(a-raw)<=Math.abs(b-raw-len)))s=a;else if(b!=null)s=b-len}return s}
function gsnDelta(raw,free,at){if(free||!gsnOn())return raw;const st=gsnCur()==='auto'?Math.min(4,uvGridStep()):gsnStep(at);return st?Math.round(raw/st)*st:raw}
function gsnName(v){const o=GSN.list.find(q=>q[0]===v);return o?o[1]:v}
function gsnSet(v){if(!GSN.list.some(o=>o[0]===v))return false;if(v!=='off')UI.arSnapLast=v;UI.arSnap=v==='auto'?undefined:v;try{saveUI()}catch(e){}try{const s=document.getElementById('st17Snap');if(s)s.value=v}catch(e){}dirty=true;gsnPaint();return true}
function gsnToggle(){const on=gsnOn();gsnSet(on?'off':(UI.arSnapLast&&UI.arSnapLast!=='off'?UI.arSnapLast:'auto'));toast(on?'Snap off: everything places freely.':'Snap on: '+gsnName(gsnCur())+'.');return true}
function gsnMenu(cx,cy){const cur=gsnCur(),it=v=>{const o=GSN.list.find(q=>q[0]===v);return{label:v==='auto'?'Adaptive grid (follows the zoom)':o[1],check:cur===v,act:()=>{gsnSet(v);toast('Snap: '+o[1]+'. Hold Alt while dragging to place freely.')}}};
  openMenu(cx,cy,[{head:'Snap in the arrangement'},{label:'Snap on',check:gsnOn(),keep:true,act:()=>{gsnToggle()}},
   {head:'Grid'},it('auto'),{head:'Bars'},it('bar8'),it('bar4'),it('bar2'),it('bar'),it('halfbar'),{head:'Notes'},it('beat'),it('half'),it('quarter'),it('eighth'),{head:'Triplets'},it('t4'),it('third'),it('sixth'),
   {head:'Also'},{label:'Snap to clip edges and the loop (magnetic)',check:!!UI.arSnapEv,keep:true,act:()=>{UI.arSnapEv=!UI.arSnapEv||undefined;try{saveUI()}catch(e){}gsnPaint()}},
   {label:'Relative: moved clips keep their offset from the grid',check:!!UI.arSnapRel,keep:true,act:()=>{UI.arSnapRel=!UI.arSnapRel||undefined;try{saveUI()}catch(e){}gsnPaint()}},
   {label:'Show sixteenth lines',check:UI.subTicks!==false,keep:true,act:()=>{UI.subTicks=UI.subTicks===false?true:false;try{saveUI()}catch(e){}dirty=true}}])}
function gsnPaint(){const b=document.getElementById('bSnap');if(!b)return;const o=GSN.list.find(q=>q[0]===gsnCur()),on=gsnOn();b.classList.toggle('off',!on);
  const l=b.querySelector('b');if(l)l.textContent=on?o[2]:'Off';b.setAttribute('aria-label','Snap: '+(on?o[1]:'off'));b.querySelector('.gsnm').style.opacity=UI.arSnapEv&&on?'1':'0'}
function gsnMount(){if(document.getElementById('gsngrp'))return;const tg=document.getElementById('tmgrp');if(!tg||!tg.parentElement)return;const g=document.createElement('div');g.className='cb';g.id='gsngrp';g.setAttribute('role','group');g.setAttribute('aria-label','Snap');
  g.innerHTML='<button id="bSnap" type="button" aria-haspopup="menu" title="Snap: what clips, loop edges, the playhead and automation lock to when you drag. Click to choose. Alt while dragging places freely."><svg class="ti gsni" viewBox="0 0 16 16" aria-hidden="true"><path class="gsnr" d="M4.3 2v5.6a3.7 3.7 0 0 0 7.4 0V2" fill="none" stroke-width="3.2"/><path class="gsnt" d="M4.3 1.6v2.8M11.7 1.6v2.8" fill="none" stroke-width="3.2"/></svg><b>Grid</b><i class="gsnm" aria-hidden="true"></i><svg class="gsnc" viewBox="0 0 10 10" aria-hidden="true"><path d="M2.5 4l2.5 2.5L7.5 4" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"/></svg></button>';
  tg.after(g);const b=g.firstChild;b.dataset.tip='Snap|What clips, loop edges, the playhead and automation lock to when you drag: an adaptive grid that follows the zoom, bars, beats, notes or triplets. A dot means clips also stick to other clip edges. Alt while dragging places freely.|snap';
  b.addEventListener('click',e=>{e.stopPropagation();const r=b.getBoundingClientRect();gsnMenu(r.left,r.bottom+4)});
  b.addEventListener('contextmenu',e=>{e.preventDefault();gsnToggle()});gsnPaint();try{window.LSP_HOOKS&&LSP_HOOKS.touch()}catch(e){}}
setTimeout(gsnMount,0);setTimeout(gsnMount,1500);
{const st=document.createElement('style');st.textContent='#ptabs>#gsngrp{order:1;margin-right:6px!important}#gsngrp #bSnap{display:flex!important;align-items:center;gap:4px;width:auto!important;padding:0 6px 0 7px!important;position:relative;color:#cfe8ff;font:var(--fw6) var(--fs1) var(--ffu);letter-spacing:.01em}#gsngrp #bSnap svg.ti{width:15px;height:15px;overflow:visible}#gsngrp #bSnap .gsnr{stroke:#ff5f66}#gsngrp #bSnap .gsnt{stroke:#dfe6f0}#gsngrp #bSnap.off .gsnr{stroke:#5f6573}#gsngrp #bSnap.off .gsnt{stroke:#8a90a0}#gsngrp #bSnap b{color:#e8f1ff}#gsngrp #bSnap.off b{color:#8a90a0}#gsngrp #bSnap b{font-weight:inherit;min-width:28px;text-align:left}#gsngrp #bSnap .gsnc{width:10px;height:10px;opacity:.7}#gsngrp #bSnap.off{color:#8a90a0}#gsngrp #bSnap .gsnm{position:absolute;right:3px;top:3px;width:4px;height:4px;border-radius:50%;background:#4cc9f0;opacity:0}';document.head.appendChild(st)}
/* the Settings row and the ruler's right-click menu show the same list and open the same menu */
FTSN.list=GSN.list.map(o=>[o[0],o[1]]);try{ST17.SN=GSN.list.map(o=>[o[0],o[0]==='auto'?'Adaptive grid: follows the zoom':o[1]])}catch(e){}
ftSnMenu=gsnMenu;{const _fs=ftSnSet;ftSnSet=function(v){const r=_fs.apply(this,arguments);if(r&&v!=='off')UI.arSnapLast=v;gsnPaint();return r}}
FT_HOOKS.snapMenu={open:gsnMenu,list:FTSN.list,set:gsnSet,toggle:gsnToggle,snap:gsnSnap};
document.addEventListener('change',e=>{if(e.target&&e.target.id==='st17Snap'){const v=e.target.value;if(v!=='off')UI.arSnapLast=v;setTimeout(gsnPaint,0)}});
addEventListener('pointerup',()=>{GSN.E=null;GSN.ad=0},true);
try{SCA.push({id:'snap.toggle',g:'edit',l:'Snap on or off',d:'',ic:'M4 3v7a6 6 0 0 0 12 0V3',run:gsnToggle});SCM.set('snap.toggle',SCA[SCA.length-1])}catch(e){}
"""
anchor="FT_HOOKS.snapMenu={open:ftSnMenu,list:FTSN.list,set:ftSnSet};\n"
rep(anchor,anchor+BLOCK.lstrip('\n'))
open(p,'w',encoding='utf-8').write(s)
print('ok')
