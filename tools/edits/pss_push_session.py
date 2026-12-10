# task PSS (Ilja, 10 Dec 2026, 01:29): the session view. Push 1 Session mode launches the clip launcher's clips and scenes (when the song
# has launcher scenes; otherwise the sections, as before), and the keyboard piano's mini Push shows a session view: clips by track and
# scene, launch, playing and queued, and clips dragged out of it (or out of the clip launcher panel) onto the arrangement.
# python3 tools/edits/pss_push_session.py index.html   (needs KBP; re-runnable after a rebase: stops if the block is already there)
import sys
p=sys.argv[1];s=open(p,encoding='utf-8').read()
if 'task PSS (Ilja' in s: print('already there');sys.exit(0)
assert 'task KBP (Ilja' in s,'needs task KBP'
anchor="\n/* the Push 1 block on the page: the brightness sliders, grouped */"
assert s.count(anchor)==1,'anchor'
blk=r"""
/* task PSS (Ilja, 10 Dec 2026): session view, like Ableton's Session View and Bitwig's clip launcher, kept simple.
   Push 1 Session mode (CC 51): when the song has clip launcher scenes (S.ses, task FT-F8), the pads are the launcher's clips: 8 tracks across
   (the track bank), 8 scenes down (the arrows scroll); a clip is lit in its colour, pulses green while it plays, blinks white while queued;
   a pad without a clip stops that track. The 8 buttons right of the pads launch the scenes (top = first). Without launcher scenes the
   sections stay the scenes, as before (task FT-C2c). The keyboard piano's mini Push (task KBP) shows the session view while the Push is in
   Session: the clips by track and scene with names, launch on click, ▶ per scene, Stop all and Back to arrangement; drag a clip out
   onto the arrangement to place it there (on the track under the pointer when it fits, else on its own track; Alt: no snap). The same drop
   works from the clip launcher panel. Redrawn on change (the launcher's listeners) and, while clips are launched and playing, 8 times a second. */
const PSS={tm:0,drag:null,ghost:null};
window.PSS=PSS;
const pssOn=()=>{try{return ftF8Ses().sc.length>0}catch(e){return false}};
const pssClip=d=>!!(d&&p1cOn(d)&&pssOn());
const pssSc=()=>ftF8Ses().sc;
function pssScState(s){let pl=0,q=0,n=0;for(const t of ftF8Tracks()){if(!ftF8Slot(t.id,s.id))continue;n++;const k=ftF8bState(t.id,s.id);if(k==='queued')q++;else if(k==='play')pl++}return!n?'empty':q?'queued':pl&&pl===n?'play':pl?'part':'idle'}
/* the Push pads and scene buttons in clip mode */
function pssPads(d){const st=d.p1,row=p1bRow(d),sc=pssSc(),so=st.so|0,A=st.pan||(st.pan=new Map());
  for(let r=0;r<8;r++){const s=sc[so+r];for(let x=0;x<8;x++){const n=36+(7-r)*8+x,t=row[x];let c=0,an=0;
    if(s&&t){const cl=ftF8Slot(t.id,s.id);if(cl){const k=ftF8bState(t.id,s.id);c=k==='play'||k==='stopping'?21:k==='queued'?3:p1Col(cl.color||t.color);an=k==='play'?1:k==='queued'?2:0}}
    if(st.led.get(n)!==c||(A.get(n)|0)!==an){st.led.set(n,c);A.set(n,an);p1Send(d,[0x90,n,c]);if(an&&c)p1Send(d,[0x90|(an===1?8:13),n,c])}}}}
function pssBtns(d){const st=d.p1,sc=pssSc(),so=st.so|0;for(let r=0;r<8;r++){const s=sc[so+r],cc=43-r,k=s?pssScState(s):'';
  const v=!s?0:k==='play'?22:k==='queued'?16:k==='empty'?1:7;if(st.btn.get(cc)!==v){st.btn.set(cc,v);p1Send(d,[0xB0,cc,v])}}}
function pssPushAll(){for(const d of CTL.devs.values())if(d.prof&&d.prof.id==='push1'&&d.p1&&!ctlOff(d)&&pssClip(d)){try{p1Pads(d);p1Btns(d);p1Disp(d)}catch(e){console.error('Fortuan 4:2:1 Push session',e)}}}
{const _p=p1Pads;p1Pads=function(d){if(pssClip(d)&&!ctlOff(d))return pssPads(d);if(d&&d.p1&&d.p1.pan)d.p1.pan.clear();return _p.apply(this,arguments)}}
{const _b=p1Btns;p1Btns=function(d){const r=_b.apply(this,arguments);try{if(pssClip(d)&&!ctlOff(d))pssBtns(d)}catch(e){console.error('Fortuan 4:2:1 Push session',e)}return r}}
{const _d=p1Disp;p1Disp=function(d){const r=_d.apply(this,arguments);try{if(pssClip(d)&&!ctlOff(d)&&!d.p1.br){const sc=pssSc(),so=d.p1.so|0;let now=null,nx=null;for(const s of sc){const k=pssScState(s);if(k==='play'&&!now)now=s;if(k==='queued'&&!nx)nx=s}
    p1Line(d,3,p1Cell([now?'Now: '+p1bA(now.n):'Clips: '+sc.length+' scenes',nx?'Next: '+p1bA(nx.n):'','Scenes '+(so+1)+'-'+Math.min(sc.length,so+8),'Note: back']))}}catch(e){console.error('Fortuan 4:2:1 Push session',e)}return r}}
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){const st=d.p1,s=a[0],c=s&0xf0;if(!st||s>=0xF0||ML.on||!pssClip(d))return _m.apply(this,arguments);const n=a[1],on=a[2]>0;
    if((c===0x90||c===0x80)&&n>=36&&n<=99){if(c===0x90&&on){const r=7-((n-36)>>3),x=(n-36)%8,t=p1bRow(d)[x],sc=pssSc()[(st.so|0)+r];
        if(t&&sc){if(ftF8Slot(t.id,sc.id))ftF8bLaunch(t.id,sc.id);else ftF8bStopT(t.id)}pssPushAll();kbpSoon()}return}
    if(c===0xB0){const ms=ctlIndex().byM.get(ctlKey('cc',s&15,n));if(ms&&ms.some(m=>m.dev==='*'||m.dev===d.name))return _m.apply(this,arguments);
      if(n>=36&&n<=43){if(on){const sc=pssSc()[(st.so|0)+43-n];if(sc)ftF8bScene(sc.id);pssPushAll();kbpSoon()}return}
      const C=P1B.CC;if(n===C.up||n===C.down){if(on){const k=p1b(d).shift?8:1;st.so=clamp((st.so|0)+(n===C.down?k:-k),0,Math.max(0,pssSc().length-8));p1All();kbpSoon()}return}}
    return _m.apply(this,arguments)}}
/* follow the launcher: its listeners on every change; a light poll while launched clips play (queued -> playing happens on the beat) */
setTimeout(()=>{try{FTL8.subs.push(()=>{pssPushAll();kbpSoon();pssPoll()})}catch(e){console.error('Fortuan 4:2:1 Push session',e)}},0);/* FTL8 is made further down the page */
function pssPoll(){if(PSS.tm)return;const need=()=>play.on&&FTL8B.st.size>0&&([...CTL.devs.values()].some(d=>d.p1&&pssClip(d))||(UI.kbMode==='push'&&!($('#kbov')||{}).hidden));
  if(!need())return;PSS.tm=setTimeout(function f(){PSS.tm=0;pssPushAll();kbpSoon();if(need())PSS.tm=setTimeout(f,125)},125)}
/* the mini Push's session view */
const PSSCSS=`.kbpu.ses .kbpg,.kbpu.ses .kbps{display:none}.kbpu .pssv{display:none}.kbpu.ses .pssv{display:grid}
.pssv{grid-column:1/-1;min-height:0;grid-template-columns:repeat(var(--n,8),minmax(0,1fr)) 22px;grid-auto-rows:minmax(0,1fr);grid-template-rows:auto;gap:3px;padding:5px;border-radius:7px;background:#07080b;box-shadow:inset 0 1px 2px rgba(0,0,0,.75),inset 0 0 0 1px rgba(255,255,255,.04);font:var(--fw6) var(--fs1)/14px var(--ffu)}
.pssv .th{height:16px;padding:0 3px;border-top:2px solid var(--c,#555);color:#cfd3db;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-size:10px}
.pssv .cl{position:relative;min-height:0;border-radius:3px;background:#15171c;overflow:hidden;color:#0b0c0f;padding:0 3px;white-space:nowrap;text-overflow:ellipsis;font-size:10px;line-height:16px;cursor:default;box-shadow:inset 0 0 0 1px rgba(255,255,255,.04)}
.pssv .cl.f{background:color-mix(in srgb,var(--c,#888) 78%,#000);color:#fff;cursor:grab;text-shadow:0 1px 1px rgba(0,0,0,.5)}
.pssv .cl.pl{box-shadow:inset 0 0 0 2px #3ecf8e}.pssv .cl.pl::before{content:'\\25B6';margin-right:2px;color:#9ff0c8}.pssv .cl.qd::before{content:'\\25B6';margin-right:2px;color:#9ff0c8;animation:pssBl .5s steps(2,jump-none) infinite}
@keyframes pssBl{50%{opacity:.2}}@media (prefers-reduced-motion:reduce){.pssv .cl.qd::before{animation:none}}
.pssv .sb{display:flex;align-items:center;justify-content:center;border-radius:50%;width:18px;height:18px;align-self:center;justify-self:center;font-size:8px;color:#8d93a3;background:#1b1d22;cursor:pointer}.pssv .sb.pl{color:#0b0c0f;background:#3ecf8e}.pssv .sb.qd{color:#0b0c0f;background:#3ecf8e;animation:pssBl .5s steps(2,jump-none) infinite}
.pssv .emp{grid-column:1/-1;align-self:center;justify-self:center;text-align:center;color:#8d93a3;font-weight:var(--fw5);display:flex;flex-direction:column;gap:6px;align-items:center}
.pssG{position:fixed;z-index:9999;pointer-events:none;padding:2px 8px;border-radius:5px;font:var(--fw6) var(--fs1)/18px var(--ffu);color:#fff;background:color-mix(in srgb,var(--c,#4c8dff) 80%,#000);box-shadow:0 4px 14px rgba(0,0,0,.5);opacity:.92}
.pssG.ok{outline:2px solid #3ecf8e}`;
{const st=document.createElement('style');st.id='pssCss';st.textContent=PSSCSS;document.head.appendChild(st)}
function pssView(w,d){let v=w.querySelector('.pssv');if(!v){v=document.createElement('div');v.className='pssv';w.insertBefore(v,w.querySelector('.kbpf'))}
  const st=d.p1,row=p1bRow(d),sc=pssSc(),so=st.so|0,R=sc.slice(so,so+8);
  if(!sc.length){const k='empty';if(v.dataset.k!==k){v.dataset.k=k;v.innerHTML='<div class="emp"><span>No clip scenes yet: the pads launch the sections.</span><span><button type="button" data-pss="sec">Clip scenes from the sections</button> <button type="button" data-pss="open">Clip launcher</button></span></div>'}return}
  const sig=row.map(t=>t.id+t.name+t.color).join()+'|'+R.map(s=>s.id+s.n+':'+pssScState(s)+':'+row.map(t=>{const c=ftF8Slot(t.id,s.id);return c?c.id+(c.name||'')+(c.color||'')+ftF8bState(t.id,s.id):''}).join()).join(';');
  if(v.dataset.k===sig)return;v.dataset.k=sig;v.style.setProperty('--n',Math.max(1,row.length));
  let h=row.map(t=>'<div class="th" style="--c:'+esc(t.color||'#555')+'" title="'+esc(t.name)+'">'+esc(t.name)+'</div>').join('')+'<div></div>';
  for(const s of R){for(const t of row){const c=ftF8Slot(t.id,s.id),k=c?ftF8bState(t.id,s.id):'';
      h+=c?'<div class="cl f'+(k==='play'||k==='stopping'?' pl':k==='queued'?' qd':'')+'" data-t="'+esc(String(t.id))+'" data-s="'+esc(s.id)+'" style="--c:'+esc(c.color||t.color||'#888')+'" title="'+esc((c.name||'Clip')+': click to launch, drag onto the arrangement to place it')+'">'+esc(c.name||'Clip')+'</div>'
        :'<div class="cl" data-t="'+esc(String(t.id))+'" data-s="'+esc(s.id)+'" title="Empty: click to stop this track"></div>'}
    const k=pssScState(s);h+='<div class="sb'+(k==='play'?' pl':k==='queued'?' qd':'')+'" data-sc="'+esc(s.id)+'" title="Launch scene '+esc(s.n)+'">▶</div>'}
  v.innerHTML=h}
{const _k=kbpPaint;kbpPaint=function(){const r=_k.apply(this,arguments);try{const ov=$('#kbov'),w=ov&&ov.querySelector('.kbpu');if(!w||kbMd()!=='push')return r;const d=p1pDev(),ses=!!(d&&d.p1&&d.p1.ses&&!d.p1.scales);
  if(w.classList.contains('ses')!==ses)w.classList.toggle('ses',ses);if(ses)pssView(w,d);
  const f=w.querySelector('.kbpf');if(f&&!f.querySelector('[data-pss]')){f.insertAdjacentHTML('beforeend','<button type="button" class="kbpa" data-pss="stop" title="Stop every launched clip">Stop all</button><button type="button" class="kbpa" data-pss="arr" title="The launched tracks play their arrangement clips again">Back to arrangement</button>')}
  if(f)for(const b of f.querySelectorAll('[data-pss]'))b.hidden=!ses||!pssOn()}catch(e){console.error('Fortuan 4:2:1 Push session',e)}return r}}
/* drop a launcher clip onto the arrangement */
function pssOverArr(e){const el=document.elementFromPoint(e.clientX,e.clientY);if(!el||!(el===arr||arr.contains(el)))return null;const{x,y}=arrPt(e);if(x<X0||y<AY)return null;
  const b=Math.max(0,snapA(V.x+(x-X0)/V.ppb,e.altKey)),yy=y-AY+V.y,t=yy>=0&&yy<TOTH?S.tracks[trackAt(yy)]:null;return{b,t}}
function pssDrop(e,tid,scid){const c=ftF8Slot(tid,scid),P=pssOverArr(e);if(!c||!P)return false;let t=P.t;if(!t||!ftF8Fits(t,c))t=S.tracks.find(x=>String(x.id)===String(tid));if(!t)return false;
  pushUndo();const k=ftF8Lay(t,c,P.b);selC=k.id;ftF8Done();toast('Placed '+(c.name||'the clip')+' on '+t.name+' at bar '+(barPos(P.b).bar+1)+'.');return true}
function pssGhost(e,c){let g=PSS.ghost;if(!g){g=PSS.ghost=document.createElement('div');g.className='pssG';document.body.appendChild(g)}g.textContent=c.name||'Clip';g.style.setProperty('--c',c.color||'#4c8dff');
  g.style.left=(e.clientX+12)+'px';g.style.top=(e.clientY+10)+'px';g.classList.toggle('ok',!!pssOverArr(e))}
function pssGhostEnd(){if(PSS.ghost){PSS.ghost.remove();PSS.ghost=null}}
document.addEventListener('pointerdown',e=>{const t=e.target;if(!t.closest||!t.closest('#kbov .kbpu'))return;
  const b=t.closest('[data-pss]');if(b){e.stopPropagation();const a=b.dataset.pss;try{if(a==='sec'){ftF8FromSections()}else if(a==='open')ftF8Open();else if(a==='stop')ftF8bStopAll();else if(a==='arr')ftF8bBack()}catch(er){console.error(er)}setTimeout(()=>{pssPushAll();kbpSoon()},0);return}
  const sb=t.closest('.pssv .sb[data-sc]');if(sb){e.stopPropagation();e.preventDefault();ftF8bScene(sb.dataset.sc);pssPushAll();kbpSoon();return}
  const cl=t.closest('.pssv .cl[data-t]');if(!cl||e.button)return;e.stopPropagation();e.preventDefault();const tid=cl.dataset.t,scid=cl.dataset.s,c=ftF8Slot(tid,scid);
  if(!c){ftF8bStopT(tid);pssPushAll();kbpSoon();return}
  const D=PSS.drag={x:e.clientX,y:e.clientY,m:false};
  const mv=ev=>{if(!D.m&&Math.hypot(ev.clientX-D.x,ev.clientY-D.y)>5)D.m=true;if(D.m)pssGhost(ev,c)},
    up=ev=>{removeEventListener('pointermove',mv,true);removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true);PSS.drag=null;pssGhostEnd();
      if(ev.type==='pointerup'){if(D.m)pssDrop(ev,tid,scid);else{ftF8bLaunch(tid,scid);pssPushAll();kbpSoon()}}};
  addEventListener('pointermove',mv,true);addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true)},true);
/* the clip launcher panel: a clip dragged out onto the arrangement is placed there (dragging onto another slot still moves it) */
addEventListener('pointermove',e=>{const d=FTL8.drag;if(!d||!d.m)return;const el=document.elementFromPoint(e.clientX,e.clientY);if(el&&el.closest&&el.closest('.ftl8')){pssGhostEnd();return}const c=ftF8Slot(d.f[0],d.f[1]);if(c)pssGhost(e,c)},true);
addEventListener('pointerup',e=>{const d=FTL8.drag;pssGhostEnd();if(!d||!d.m)return;const el=document.elementFromPoint(e.clientX,e.clientY);if(el&&el.closest&&el.closest('.ftl8'))return;if(pssDrop(e,d.f[0],d.f[1]))FTL8.drag=null},true);
"""
s=s.replace(anchor,blk+anchor)
open(p,'w',encoding='utf-8').write(s);print('ok')
