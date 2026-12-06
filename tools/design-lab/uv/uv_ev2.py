#!/usr/bin/env python3
"""Task UV EV2 (lane O; Ilja, 6 Dec 2026, 18:08 Brussels), on top of EV1:
1. Link clips: with two or more clips of one kind selected, a Link button sits at the top right of the selection. It is grey and faint, and
   it lights up as the pointer comes closer. The clip menu has 'Link N selected clips', and for a single clip 'Link with its N copies'
   (the copies EV1 finds). Linking makes every clip a linked copy (task FT-F1's clip.link) of the clip clicked last; when their notes,
   settings or envelopes differ, a dialog says so first. One undo step.
2. The envelope editor follows the selection: clicking another clip switches it to that clip, picking another track switches it to that
   track's clip at the playhead (or its first clip). The lane being edited stays.
python3 tools/design-lab/uv/uv_ev2.py [index.html]. Needs EV1."""
import sys
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(P, encoding='utf-8').read()
assert 'task UV EV1' in s, 'EV1 first'
assert 'task UV EV2' not in s, 'already applied'
ANCHOR = '/* ===== end task UV EV1 ===== */\n'
assert s.count(ANCHOR) == 1, 'anchor'
for need in ('function clipMenu(x,y,t,c){', 'function openMenu(', 'function lkSnap', 'let ARRC=null'):
    assert need in s or need.replace('function ', 'const ') in s, need

JS = r"""/* ===== task UV EV2 (6 Dec 2026, Ilja): link selected clips (a button that lights up as the pointer comes near, and the clip menu);
   the envelope editor follows the selected clip or track (tools/design-lab/uv/uv_ev2.py) ===== */
const UVLK={el:null,st:null,menu:null,p:0};
/* the selected clips that can be linked: two or more of one kind on tracks that are not frozen, not already one group */
function uvLkSel(){const ids=SELCS.size?SELCS:new Set(selC?[selC]:[]),L=[];if(ids.size<2)return null;
  S.tracks.forEach((t,i)=>{if(t.frz||HIDT.has(t))return;for(const c of t.clips)if(ids.has(c.id))L.push({t,c,i})});
  const pick=L.find(x=>x.c.id===selC)||L[0];if(!pick)return null;const k=lkKind(pick.c),same=L.filter(x=>lkKind(x.c)===k);if(same.length<2)return null;
  if(same[0].c.link&&same.every(x=>x.c.link===same[0].c.link))return null;return{L:same,P:pick.c}}
async function uvLkLink(L,P){if(!L||L.length<2)return 0;const kind=lkKind(P);L=L.filter(x=>lkKind(x.c)===kind);if(L.length<2){toast('Pick two or more clips of the same kind to link.');return 0}
  const n0=lkContent(P),e0=lkEnv(P),dn=L.some(x=>lkContent(x.c)!==n0),de=L.some(x=>lkEnv(x.c)!==e0);
  if(dn||de){const what=[dn?(P.notes?'notes':'gain and warp'):'',de?'envelopes':''].filter(Boolean).join(' and ');
    const v=await askChoice('Link '+L.length+' clips','These clips have different '+what+'. Linked clips share them, so all '+L.length+' will take the '+what+' of '+(P.name||'the clip you clicked last')+'. Undo brings the old ones back.',[{label:'Cancel',v:0},{label:'Link',v:1,cls:'pri'}]);if(!v)return 0}
  pushUndo();if(LK.S!==S)lkBaseAll();const id=P.link||lkId();
  for(const{c} of L){if(c!==P&&(dn||de))lkCopyTo(P,c,{n:dn,e:de});c.link=id}for(const{c} of L)LK.base.set(c.id,lkSnap(c));
  changed(false);dirty=true;toast('Linked '+lkGroup(id).length+' clips: editing the '+(P.notes?'notes':'gain, warp')+' or envelopes of one changes all of them.');uvLkPaint();return L.length}
/* the button */
function uvLkBtn(){if(UVLK.el&&UVLK.el.isConnected)return UVLK.el;const a=document.getElementById('arr');if(!a)return null;
  if(!document.getElementById('uvLkCss')){const st=document.createElement('style');st.id='uvLkCss';st.textContent=
    '#uvLkB{position:absolute;z-index:3;display:flex;align-items:center;gap:5px;height:22px;padding:0 9px 0 7px;border-radius:11px;font:600 11px Inter,system-ui,sans-serif;cursor:pointer;'+
    'color:color-mix(in srgb,#fff calc(45% + var(--p,0) * 55%),#8a8f9c);background:color-mix(in srgb,var(--sel,#7aa7ff) calc(var(--p,0) * 85%),rgba(28,30,36,.88));'+
    'border:1px solid color-mix(in srgb,var(--sel,#7aa7ff) calc(30% + var(--p,0) * 70%),rgba(255,255,255,.14));opacity:calc(.38 + var(--p,0) * .62);'+
    'box-shadow:0 2px 8px rgba(0,0,0,.45),0 0 calc(var(--p,0) * 18px) color-mix(in srgb,var(--sel,#7aa7ff) 70%,transparent);transition:transform .12s}'+
    '#uvLkB[hidden]{display:none}#uvLkB.near{transform:scale(1.06)}#uvLkB svg{width:13px;height:13px}';document.head.appendChild(st)}
  const b=document.createElement('button');b.id='uvLkB';b.type='button';b.hidden=true;b.title='Link the selected clips: edit one, every copy changes';
  b.innerHTML='<svg viewBox="0 0 16 16"><path d="M8 12l4-4M6.5 9.5l-2 2a2.5 2.5 0 0 0 3.5 3.5l2-2M13.5 10.5l2-2a2.5 2.5 0 0 0-3.5-3.5l-2 2" transform="translate(-2 -2)" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"/></svg><span></span>';
  b.addEventListener('pointerdown',e=>{e.stopPropagation()});b.addEventListener('click',e=>{e.stopPropagation();const st=uvLkSel();if(st)uvLkLink(st.L,st.P)});
  const hc=document.getElementById('hdrcol');(hc&&hc.parentElement===a.parentElement?hc:a).after(b);return UVLK.el=b}
function uvLkPaint(){try{uvLkPaint1()}catch(e){console.error('task UV EV2',e)}}
function uvLkPaint1(){const st=uvLkSel();UVLK.st=st;let b=UVLK.el;if(!st||(typeof ad!=='undefined'&&ad)){if(b&&!b.hidden)b.hidden=true;return}b=uvLkBtn();if(!b)return;
  const a=document.getElementById('arr');let x1=-1e9,y0=1e9;for(const x of st.L){const G=clipGeom(x.i,x.c);x1=Math.max(x1,G.x+G.w);y0=Math.min(y0,G.y)}
  const bw=b.offsetWidth||70,X=clamp(x1-bw,X0+4,X0+arrW-bw-6),Y=Math.max(AY+2,y0-26);if(Y>a.clientHeight-(BY||0)-24||x1<X0){b.hidden=true;return}
  b.style.left=a.offsetLeft+X+'px';b.style.top=a.offsetTop+Y+'px';b.querySelector('span').textContent='Link '+st.L.length;b.style.setProperty('--sel',lkSel(1));b.hidden=false}
document.addEventListener('pointermove',e=>{const b=UVLK.el;if(!b||b.hidden)return;const r=b.getBoundingClientRect(),dx=Math.max(r.left-e.clientX,0,e.clientX-r.right),dy=Math.max(r.top-e.clientY,0,e.clientY-r.bottom),d=Math.hypot(dx,dy),p=+clamp(1-d/200,0,1).toFixed(2);
  if(p!==UVLK.p){UVLK.p=p;b.style.setProperty('--p',p);b.classList.toggle('near',d<1)}},{passive:true});
/* the clip menu */
{const _cm=clipMenu;clipMenu=function(x,y,t,c){UVLK.menu={t,c};try{return _cm.apply(this,arguments)}finally{UVLK.menu=null}}}
{const _om=openMenu;openMenu=function(cx,cy,items){const M=UVLK.menu;if(M&&Array.isArray(items)){UVLK.menu=null;try{let L=null,lab='';
    if(SELCS.size>1&&SELCS.has(M.c.id)){const st=uvLkSel();if(st){L=st.L;lab='Link '+L.length+' selected clips'}}
    else{const G=uvEwGroup(M.c).filter(x=>x.c===M.c||!x.t.frz&&!(M.c.link&&x.c.link===M.c.link));if(G.length>1&&G.some(x=>x.c!==M.c)){L=G;lab='Link with its '+(G.length-1)+' cop'+(G.length===2?'y':'ies')}}
    if(L){let i=items.findIndex(o=>o&&o.label==='Duplicate as linked copy');if(i<0)i=items.findIndex(o=>o&&o.label==='Duplicate');const P=M.c,it={label:lab,sub:'edit one, every copy changes',dis:!!M.t.frz,act:()=>uvLkLink(L,P)};
      items=i>=0?items.slice(0,i+1).concat([it],items.slice(i+1)):items.concat([it])}}catch(e){console.error('task UV EV2',e)}}return _om.call(this,cx,cy,items)}}
/* the envelope editor follows the selection */
const UVEF={c:undefined,t:undefined};
function uvEfMark(){UVEF.c=selC;UVEF.t=selT}
function uvEfTo(t,c){if(!ENVW||!t||!c||c===ENVW.c)return;ENVW.t=t;ENVW.c=c;UVEW.S=S;const G=uvEwGroup(c);UVEW.ids=G.map(x=>x.c.id);uvEwBase(G);try{renderEnvEditor()}catch(e){console.error('task UV EV2',e)}uvEwPaint()}
function uvEfCheck(){if(!uvEwOpen()){UVEF.c=UVEF.t=undefined;return}if(UVEF.c===undefined){uvEfMark();return}
  if(selC!==UVEF.c){uvEfMark();const f=selC&&findClip(selC);if(f)uvEfTo(f.t,f.c);return}
  if(selT!==UVEF.t){uvEfMark();const t=S.tracks.find(q=>q.id===selT);if(!t||t===ENVW.t||!t.clips.length)return;const b=curDisp(),c=t.clips.find(q=>b>=q.start&&b<q.start+q.len)||[...t.clips].sort((p,q)=>p.start-q.start)[0];uvEfTo(t,c)}}
{const _o=openEnvEditor;openEnvEditor=function(){const r=_o.apply(this,arguments);uvEfMark();return r}}
{const _d=drawArr;drawArr=function(){const r=_d.apply(this,arguments);if(ENVW)setTimeout(()=>{try{uvEfCheck()}catch(e){console.error('task UV EV2',e)}},0);if(UVLK.el&&!UVLK.el.hidden||SELCS.size>1)uvLkPaint();return r}}
/* ===== end task UV EV2 ===== */
"""
s = s.replace(ANCHOR, ANCHOR + JS, 1)
open(P, 'w', encoding='utf-8').write(s)
print('task UV EV2 applied')
