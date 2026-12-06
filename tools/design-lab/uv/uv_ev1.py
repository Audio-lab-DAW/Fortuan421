#!/usr/bin/env python3
"""Task UV EV1 (lane O; Ilja's live session, 6 Dec 2026, 17:29 and 17:45 Brussels): the clip envelope editor.
1. While the envelope editor is open, an envelope edit of one clip goes to every copy of that clip (same notes and length for MIDI,
   same audio, offset and length for audio, or the clip's linked copies), in the same undo step. Only the lanes that changed are copied,
   so a copy keeps its own other envelopes. Only while the editor is open; the copies hold plain points, so save and reopen keep them.
   After an undo the editor follows the restored clip (it used to keep editing the old object).
2. Shapes made of straight lines (triangle, saw, ramps with no curve, flat, square, random steps) make only their corner points;
   points that sit on the straight line between their neighbours are dropped. Sine, swell and curved ramps keep their points.
3. The clips the editor edits light up together inside one box (a layer over the arrangement, so the tile cache never holds it):
   hovering a lane's Envelope editor button previews it (dashed), hovering the editor window makes it brighter.
python3 tools/design-lab/uv/uv_ev1.py [index.html]. The anchor must occur exactly once."""
import sys
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(P, encoding='utf-8').read()
assert 'task UV EV1' not in s, 'already applied'
ANCHOR = 'function askChoice(title,text,btns,icon){'
assert s.count(ANCHOR) == 1, 'anchor'
for need in ('function envGen(c,k,o){', 'function openEnvEditor(t,c,k0){', 'function renderEnvEditor(){', 'function uvATouch(k,t){',
             'function lkCopyTo(src,dst,what){', 'function lkKind', 'function clipGeom(i,c){'):
    assert need in s or need.replace('function ', 'const ') in s, need

JS = r"""/* ===== task UV EV1 (6 Dec 2026, Ilja): the envelope editor edits every copy of its clip, straight shapes make only corner points,
   and the clips it edits light up together in one box (tools/design-lab/uv/uv_ev1.py) ===== */
const UVEW={S:null,ids:[],base:new Map(),hov:null,inWin:false,busy:false,el:null};
/* what a plain copy shares with its original: MIDI the notes, offset and length; audio the recording, offset and length */
function uvEwKey(c){if(!c)return null;if(c.notes){if(!c.notes.length)return null;return'm|'+c.len+'|'+(+c.off||0)+'|'+lkJ(c.notes.map(n=>[n.s,n.p,n.l,n.v,n.m?1:0]))}
  if(c.buf)return'a|'+c.buf+'|'+(+c.off||0)+'|'+c.len;return null}
function uvEwGroup(c){if(!c)return[];const out=[],kind=lkKind(c);let k;
  for(const t of S.tracks)for(const d of t.clips){if(d===c){out.push({t,c:d});continue}if(lkKind(d)!==kind)continue;
    if(c.link&&d.link===c.link){out.push({t,c:d});continue}if(d.len!==c.len)continue;if(k===undefined)k=uvEwKey(c);if(k&&uvEwKey(d)===k)out.push({t,c:d})}
  return out}
/* per lane: the points in content time, and whether the lane is off */
function uvEwSnap(c){const o={},sh=+c.off||0;for(const k in c.env||{}){const p=c.env[k];o[k]=Array.isArray(p)&&p.length?lkJ(p.map(q=>Object.assign({},q,{b:Math.round((q.b+sh)*1e6)/1e6}))):'[]'}
  for(const k in c.envOff||{})o['off:'+k]=c.envOff[k]?'1':'0';return o}
const uvEwDef=k=>k.startsWith('off:')?'0':'[]';
function uvEwDiff(a,b){const ks=[];for(const k of new Set([...Object.keys(a),...Object.keys(b)]))if((a[k]??uvEwDef(k))!==(b[k]??uvEwDef(k)))ks.push(k);return ks}
function uvEwOpen(){const w=document.getElementById('envWin');return!!(ENVW&&w&&!w.hidden)}
function uvEwBase(G){UVEW.base.clear();for(const x of G)UVEW.base.set(x.c.id,uvEwSnap(x.c))}
/* a new song state (undo, redo, another tab): the editor follows its clip by id */
function uvEwRebind(){UVEW.S=S;UVEW.base.clear();UVEW.ids=[];if(!ENVW)return;const f=findClip(ENVW.c.id);
  if(!f){const w=document.getElementById('envWin'),x=w&&w.querySelector('.fwc');if(x)x.click();else ENVW=null;return}
  ENVW.t=f.t;ENVW.c=f.c;const G=uvEwGroup(f.c);UVEW.ids=G.map(x=>x.c.id);uvEwBase(G);setTimeout(()=>{try{renderEnvEditor()}catch(e){}},0)}
/* after an edit: the copy whose lanes moved away from what it held is the edited one; its changed lanes go to the others */
function uvEwSync(pref){if(!uvEwOpen()||UVEW.busy)return 0;if(UVEW.S!==S){uvEwRebind();return 0}
  const G=uvEwGroup(ENVW.c);UVEW.ids=G.map(x=>x.c.id);if(G.length<2){uvEwBase(G);return 0}
  let src=null,ks=null;for(const c of[pref,ENVW.c,...G.map(x=>x.c)]){if(!c||!UVEW.ids.includes(c.id))continue;const b=UVEW.base.get(c.id);if(!b)continue;const d=uvEwDiff(b,uvEwSnap(c));if(d.length){src=c;ks=d;break}}
  let n=0;if(src){UVEW.busy=true;try{for(const{t,c:d}of G){if(d===src)continue;const sh=(+src.off||0)-(+d.off||0);d.env=d.env&&typeof d.env==='object'?d.env:{};
      for(const k of ks){if(k.startsWith('off:')){const q=k.slice(4);d.envOff=d.envOff||{};d.envOff[q]=!!(src.envOff&&src.envOff[q]);continue}
        const p=(src.env||{})[k];d.env[k]=Array.isArray(p)?p.map(q=>Object.assign({},q,{b:Math.round((q.b+sh)*1e6)/1e6})):[];try{uvATouch(k,t)}catch(e){}}
      if(d.link&&LK.base.has(d.id))LK.base.set(d.id,lkSnap(d));n++}}finally{UVEW.busy=false}dirty=true}
  uvEwBase(G);return n}
{const _c=changed;changed=function(){const r=_c.apply(this,arguments);try{if(uvEwOpen())uvEwSync(typeof ad!=='undefined'&&ad&&ad.c);else if(UVEW.base.size){UVEW.base.clear();UVEW.ids=[]}}catch(e){console.error('task UV EV1',e)}uvEwPaint();return r}}
/* a point dragged in a clip lane: the copies follow while it moves */
{const _t=uvATouch;uvATouch=function(k,t){const r=_t.apply(this,arguments);if(!UVEW.busy&&typeof ad!=='undefined'&&ad&&ad.c&&UVEW.ids.includes(ad.c.id)&&uvEwOpen())try{uvEwSync(ad.c)}catch(e){console.error('task UV EV1',e)}return r}}
{const _o=openEnvEditor;openEnvEditor=function(t,c){const r=_o.apply(this,arguments);try{UVEW.S=S;const G=uvEwGroup(ENVW&&ENVW.c);UVEW.ids=G.map(x=>x.c.id);uvEwBase(G);UVEW.hov=null}catch(e){console.error('task UV EV1',e)}uvEwPaint();return r}}
{const _r=renderEnvEditor;renderEnvEditor=function(){const r=_r.apply(this,arguments);try{const w=document.getElementById('envWin');if(w&&ENVW){const n=UVEW.ids.length||1,b=w.querySelector('.evbtn .pri');
    if(b&&n>1)b.textContent='Apply to all '+n+' copies';const h=w.querySelector('p.evh');if(h&&!w.querySelector('.uvewn')){const p=document.createElement('p');p.className='evh uvewn';h.before(p)}
    const p=w.querySelector('.uvewn');if(p){p.textContent=n>1?'Editing '+n+' copies of '+(ENVW.c.name||'this clip')+' at once: they light up in the arrangement.':'';p.hidden=n<2}}}catch(e){console.error('task UV EV1',e)}uvEwPaint();return r}}
/* shapes: triangle and saw from their exact corners (phase included), then every shape loses the points on a straight line */
function uvEwLin(c,k,o){const L=c.len,d=o.depth/100,ctr=o.center,per=4/Math.max(.0625,o.rate),ph=(o.phase||0)/360,val=u=>clamp(ctr+d*(u-.5),0,1),uAt=b=>(((b/per)+ph)%1+1)%1,n=[];
  if(o.shape==='tri'){const f=b=>1-Math.abs(uAt(b)*2-1);n.push({b:0,v:val(f(0))});for(let j=Math.floor(2*ph)+1;;j++){const b=(j/2-ph)*per;if(b>=L-1e-6)break;if(b>1e-6)n.push({b,v:val(j%2?1:0)})}n.push({b:L,v:val(f(L))})}
  else{const sm=Math.max(.001,per*.02);n.push({b:0,v:val(1-uAt(0))});for(let j=Math.floor(ph)+1;;j++){const b=(j-ph)*per;if(b>=L-1e-6)break;if(b-sm>n[n.length-1].b+1e-6)n.push({b:b-sm,v:val(0)});n.push({b,v:val(1)})}n.push({b:L,v:val(1-uAt(L))})}
  c.env=c.env||{};c.env[k]=n}
function uvEwThin(p){if(!Array.isArray(p)||p.length<3)return p;const out=[p[0]];for(let i=1;i<p.length-1;i++){const a=out[out.length-1],q=p[i],z=p[i+1],sp=z.b-a.b;
    if(a.c||q.c||sp<=1e-9){out.push(q);continue}if(Math.abs(a.v+(z.v-a.v)*(q.b-a.b)/sp-q.v)>1e-4)out.push(q)}out.push(p[p.length-1]);return out}
{const _g=envGen;envGen=function(c,k,o){if(o&&(o.shape==='tri'||o.shape==='saw'))uvEwLin(c,k,o);else _g.apply(this,arguments);try{if(c.env&&c.env[k])c.env[k]=uvEwThin(c.env[k])}catch(e){console.error('task UV EV1',e)}}}
/* the box: a layer over the arrangement's grid, laid out again after every arrangement frame */
function uvEwLayer(){if(UVEW.el&&UVEW.el.isConnected)return UVEW.el;const a=document.getElementById('arr');if(!a)return null;
  if(!document.getElementById('uvEwCss')){const st=document.createElement('style');st.id='uvEwCss';st.textContent=
    '#uvEw{position:absolute;overflow:hidden;pointer-events:none;z-index:1}#uvEw[hidden]{display:none}'+
    '#uvEw .uvewc{position:absolute;border-radius:4px;background:color-mix(in srgb,var(--c) 15%,transparent)}'+
    '#uvEw .uvewb{position:absolute;border:1.5px solid var(--c);border-radius:8px;background:color-mix(in srgb,var(--c) 4%,transparent);box-shadow:0 0 0 1px rgba(0,0,0,.4),0 0 16px color-mix(in srgb,var(--c) 40%,transparent),inset 0 0 18px color-mix(in srgb,var(--c) 10%,transparent);transition:box-shadow .15s,background .15s}'+
    '#uvEw.pv .uvewb{border-style:dashed;box-shadow:0 0 0 1px rgba(0,0,0,.4)}#uvEw.pv .uvewc{background:color-mix(in srgb,var(--c) 10%,transparent)}'+
    '#uvEw.hot .uvewb{background:color-mix(in srgb,var(--c) 8%,transparent);box-shadow:0 0 0 1px rgba(0,0,0,.4),0 0 26px color-mix(in srgb,var(--c) 65%,transparent),inset 0 0 22px color-mix(in srgb,var(--c) 16%,transparent)}#uvEw.hot .uvewc{background:color-mix(in srgb,var(--c) 24%,transparent)}'+
    '#uvEw .uvewl{position:absolute;font:600 10px Inter,system-ui,sans-serif;line-height:15px;padding:0 6px;border-radius:4px;background:var(--c);color:#101114;white-space:nowrap;box-shadow:0 1px 4px rgba(0,0,0,.45)}';
    document.head.appendChild(st)}
  const el=document.createElement('div');el.id='uvEw';el.hidden=true;a.after(el);return UVEW.el=el}
function uvEwPaint(){try{uvEwPaint1()}catch(e){console.error('task UV EV1',e)}}
function uvEwPaint1(){const on=uvEwOpen(),hv=!on&&UVEW.hov;let el=UVEW.el;if(!on&&!hv){if(el&&!el.hidden)el.hidden=true;return}el=uvEwLayer();if(!el)return;
  let k,ids;if(on){k=ENVW.k;ids=new Set(UVEW.ids.length?UVEW.ids:[ENVW.c.id])}else{k=hv.k;ids=new Set(hv.ids)}
  const a=document.getElementById('arr'),R=[];if(!TRY.length||TRY.length!==S.tracks.length)layoutRows();
  S.tracks.forEach((t,i)=>{if(HIDT.has(t))return;for(const c of t.clips){if(!ids.has(c.id))continue;const G=clipGeom(i,c),y0=AY+TRY[i]-V.y;R.push({x:G.x,y:G.y,w:G.w,h:G.h,y1:y0+V.th+((t.lanes&&t.lanes.length)||0)*LH,ly:y0+V.th,lh:((t.lanes&&t.lanes.length)||0)*LH})}});
  if(!R.length){el.hidden=true;return}
  const W=arrW,H=Math.max(0,a.clientHeight-AY-(BY||0));Object.assign(el.style,{left:a.offsetLeft+X0+'px',top:a.offsetTop+AY+'px',width:W+'px',height:H+'px'});el.style.setProperty('--c',dsAutoCol(k));
  el.classList.toggle('pv',!on);el.classList.toggle('hot',on&&UVEW.inWin);
  const P=4,x0=Math.min(...R.map(r=>r.x))-P,x1=Math.max(...R.map(r=>r.x+r.w))+P,y0=Math.min(...R.map(r=>r.y))-P,y1=Math.max(...R.map(r=>r.y1))+P-2,ox=X0,oy=AY;
  let h='';for(const r of R){h+=`<i class="uvewc" style="left:${r.x-ox}px;top:${r.y-oy}px;width:${r.w}px;height:${r.h}px"></i>`;if(r.lh)h+=`<i class="uvewc" style="left:${r.x-ox}px;top:${r.ly-oy}px;width:${r.w}px;height:${r.lh}px"></i>`}
  const n=R.length,lab=(on?(n>1?'Editing '+n+' copies':'Editing this clip'):(n>1?'Envelope editor edits '+n+' copies':'Envelope editor edits this clip'))+' · '+(ENVNAME[k]||laneInfo(k).name);
  const ly=y0-oy>=18?y0-oy-17:y0-oy+4;
  h+=`<i class="uvewb" style="left:${x0-ox}px;top:${y0-oy}px;width:${x1-x0}px;height:${y1-y0}px"></i><b class="uvewl" style="left:${Math.max(4,x0-ox+6)}px;top:${ly}px">${esc(lab)}</b>`;
  if(el.innerHTML!==h)el.innerHTML=h;el.hidden=false}
{const _d=drawArr;drawArr=function(){const r=_d.apply(this,arguments);if(UVEW.el&&!UVEW.el.hidden||UVEW.hov||ENVW)uvEwPaint();return r}}
/* hover: a lane's Envelope editor button shows the clips it would edit; the editor window brightens the box */
document.addEventListener('pointerover',e=>{try{const T=e.target;const inW=!!(T.closest&&T.closest('#envWin'));if(inW!==UVEW.inWin){UVEW.inWin=inW;uvEwPaint()}
  const b=T.closest&&T.closest('.lhd [data-la=ed]');let hv=null;if(b&&!uvEwOpen()){const lh=b.closest('.lhd'),t=S.tracks.find(q=>q.id===lh.dataset.id);if(t){const c=t.clips.find(q=>q.id===selC)||t.clips[0];if(c)hv={k:lh.dataset.ek,ids:uvEwGroup(c).map(x=>x.c.id)}}}
  if(!!hv!==!!UVEW.hov||hv&&UVEW.hov&&hv.k!==UVEW.hov.k){UVEW.hov=hv;uvEwPaint()}}catch(er){console.error('task UV EV1',er)}},true);
document.addEventListener('click',e=>{if(e.target.closest&&e.target.closest('#envWin .fwc'))setTimeout(uvEwPaint,0)});
document.addEventListener('pointerdown',e=>{if(UVEW.hov&&e.target.closest&&e.target.closest('.lhd [data-la=ed]'))UVEW.hov=null},true);
/* ===== end task UV EV1 ===== */
"""
s = s.replace(ANCHOR, JS + ANCHOR, 1)
open(P, 'w', encoding='utf-8').write(s)
print('task UV EV1 applied')
