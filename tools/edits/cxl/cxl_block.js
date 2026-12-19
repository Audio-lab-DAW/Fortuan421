/* ===== task CXL (Ilja, 17 Dec 2026, 05:06 to 05:21): Cortex that makes sense.
   1. Microphone in one place: "you can just put it on the microphone, press listening, and then it should go listen". The Microphone box is the
      FIRST box of the Sound tab: pick the microphone, press Listen, sing. Listen switches Cortex to the microphone by itself; pressing it again
      gives it back to the notes. The Input menu left the Output box (it now sits with Tracking, as "Plays from", for sidechain use).
   2. A layout in signal order (research: docs/design/parameter-placement.md): Microphone > Model > Pitch and Tone > Output on the first tab;
      Input and Performer became one tab, Playing (how it follows you); Layers, Map, Train as before. Five tabs instead of six.
   3. The picture on the left can be touched: drag the dot to blend the models (Morph with two models, Map X/Y with three or four), press a
      corner (A to D) to put a model there or take it away, press anywhere to jump; on Harmonics drag across the bars to set how many harmonics
      play. Events only: no loop, timer or canvas of its own; the picture repaints through the kit when a value changes. Off: UI.cxlX=false + reload. ===== */
const CXL={drag:null,on:()=>{try{return UI.cxlX!==false&&UI.crxOn!==false}catch(e){return true}}};
if(CXL.on())try{
  CRXR.gI=[['mix','level'],[]];
  {const s=CRXR.sec.find(x=>x[0]==='Tracking');if(s&&!s[2].includes('src'))s[2]=['src',...s[2]]}
  {const s=CRXR.sel.find(x=>x[0]==='src');if(s){s[1]='Plays from';s[2]=[['MIDI','Notes (MIDI)'],['Audio','Microphone or track'],['Sidechain','Sidechain']]}}
  CRXR.tabs=[['Sound',[['Model'],['Pitch','Tone'],['glob']],'The microphone, which instrument it is, its pitch and tone, the output'],
    ['Playing',[['Tracking'],['Loudness'],['Performer'],['Voices']],'How it follows your voice or your notes: tracking, loudness, vibrato, scoops and voices'],
    CRXR.tabs.find(t=>t[0]==='Layers'),CRXR.tabs.find(t=>t[0]==='Map'),CRXR.tabs.find(t=>t[0]==='Train')].filter(Boolean);
  /* the Microphone box moves to the front of the Sound tab, in a column of its own */
  {const _p=phiPanel;phiPanel=function(r,t,I){let h=_p.apply(this,arguments);if(!r||r.type!=='cortex'||!t)return h;
    const i=h.indexOf('<section class="phis cxm"');if(i<0)return h;const j=h.indexOf('</section>',i);if(j<0)return h;
    let sec=h.slice(i,j+10);const rest=h.slice(0,i)+h.slice(j+10),k=rest.indexOf('<section class="phis" data-ps="Model">'),c=k<0?-1:rest.lastIndexOf('<div class="phicol">',k);if(c<0)return h;
    sec=sec.replace('class="phis cxm"','class="phis cxm cxl"').replace('<span>Input device</span>','<span>Microphone</span>').replace('>Listening</button>','>Listening · press to stop</button>');
    return rest.slice(0,c)+'<div class="phicol">'+sec+'</div>'+rest.slice(c)}}
  /* Listen is the one switch: off gives Cortex back to the notes */
  {const _l=cxmListen;cxmListen=function(t){const id=String(t.id),was=CXM.on.has(id),r=_l.apply(this,arguments);
    if(was&&!CXM.on.has(id)&&t.inst&&t.inst.src==='Audio'){t.inst.src='MIDI';CXM.st.set(id,{last:['idle','Not listening. Notes play Cortex again.']});changed(false);try{nbMonSync(true)}catch(e){}try{renderFx()}catch(e){}}return r}}
  /* the picture: what is where (same numbers as crxPaint2) */
  const cxlGeo=(w,h)=>{const ready=crxReady(),top=26,bot=h-(ready?36:44),mh=bot-top,mx=10,mw=Math.round(w*.62),Wd=mw-20;return{top,mh,mx,Wd,x0:mx+8,xw:Wd-16,y0:top+10,yh:mh-20,hh:Math.round(mh*.66)}};
  const cxlFour=p=>!!((p.mc&&p.mc!=='none')||(p.md&&p.md!=='none')),cxlHas=(p,i)=>{const v=p['m'+'abcd'[i]];return!!(v&&v!=='none')};
  const cxlInst=cv=>{if(cv.classList.contains('phiviz')){const t=S.tracks.find(x=>String(x.id)===cv.dataset.pht);if(t&&phiOK(t.inst,'cortex'))return t.inst}else{const D=cv.closest('.dev.phdev'),f=D&&phyOfD(D);if(f&&f.type==='cortex')return f.p}return null};
  const cxlPaint=(g,w,h,f)=>{const p=f.p||{},G=cxlGeo(w,h),un=(window.LOOK||{}).unit||'#e8a255',d=CXL.drag;
    if(p.dview==='Harmonics'){const n=Math.max(8,Math.min(64,+p.hcount||64)),x=10+(w-20)*n/64;g.save();g.globalAlpha=d&&d.k==='h'?.9:.45;g.strokeStyle=un;g.lineWidth=1;g.setLineDash([3,3]);g.beginPath();g.moveTo(x+.5,G.top+2);g.lineTo(x+.5,G.top+G.hh);g.stroke();g.restore();
      txt(g,n+' harmonics',Math.min(x+4,w-70),G.top+11,d&&d.k==='h'?un:'rgba(255,255,255,.5)',8.5);return}
    /* an empty corner shows a plus: press it to put a model there */
    g.save();for(let i=1;i<4;i++){if(cxlHas(p,i))continue;const X=G.x0+G.xw*(i&1),Y=G.y0+G.yh*(i>>1);g.globalAlpha=.4;g.strokeStyle='#ff7ab6';g.lineWidth=1;g.setLineDash([2,3]);g.beginPath();g.arc(X,Y,6,0,2*Math.PI);g.stroke();g.setLineDash([]);
      g.beginPath();g.moveTo(X-3,Y);g.lineTo(X+3,Y);g.moveTo(X,Y-3);g.lineTo(X,Y+3);g.stroke();txt(g,'ABCD'[i],X+((i&1)?-12:12),Y+((i>>1)?-9:15),'rgba(255,255,255,.4)',9,(i&1)?'right':'left')}g.restore();
    if(d&&d.k==='b'){const four=cxlFour(p),s=four?'X '+Math.round(+p.mapx||0)+'%  Y '+Math.round(+p.mapy||0)+'%':'Morph '+Math.round(+p.morph||0)+'%',X=G.x0+G.xw*(four?(+p.mapx||0):(+p.morph||0))/100,Y=four?G.y0+G.yh*(+p.mapy||0)/100:G.y0;
      txt(g,s,Math.max(G.mx+4,Math.min(X-20,G.mx+G.Wd-70)),Y+(Y>G.y0+G.yh*.5?-13:22),un,9)}};
  {const base=CRXR.paint,bk=CRXR.key;const pt=function(g,w,h,f,v,sc){base.apply(this,arguments);try{if(UI.crxOn!==false)cxlPaint(g,w,h,f)}catch(e){}};
    const kx=p=>','+(CXL.drag?CXL.drag.k:'')+','+((p&&p.hcount)||'');CRXR.paint=pt;CRXR.key=I=>bk(I)+kx(I);
    try{const q=PHY.reg.cortex;if(q){const qk=q.key;q.paint=pt;q.key=f=>qk(f)+kx(f&&f.p&&typeof f.p==='object'?f.p:f)}}catch(e){}}
  /* the touch: press, drag, release (pointer captured by the picture; nothing runs between events) */
  const cxlSet=(I,cv,x,y)=>{const G=cxlGeo(CRXTAB.w,CRXTAB.h),d=CXL.drag;let ch=false;const put=(k,v)=>{if(I[k]!==v){I[k]=v;ch=true}};
    if(d.k==='h')put('hcount',Math.max(8,Math.min(64,Math.round((x-10)/(CRXTAB.w-20)*64))));
    else{const u=Math.round(Math.max(0,Math.min(1,(x-G.x0)/G.xw))*100),v=Math.round(Math.max(0,Math.min(1,(y-G.y0)/G.yh))*100);if(cxlFour(I)){put('mapx',u);put('mapy',v)}else if(cxlHas(I,1))put('morph',u)}
    if(ch){changed(false);try{const D=cv.closest('.dev');if(D)for(const el of D.querySelectorAll('[data-c]')){const c=el.dataset.c;if(/:(morph|mapx|mapy|hcount)$/.test(c))paintCtl(el)}}catch(e){}}return ch};
  const cxlMenu=(e,cv,i)=>{const D=cv.closest('.dev'),s=D&&D.querySelector('select[data-phs="m'+'abcd'[i]+'"]');if(!s)return;const items=[{head:'Model '+'ABCD'[i]}];let grp='';
    for(const o of s.options){const g=o.parentElement&&o.parentElement.tagName==='OPTGROUP'?o.parentElement.label:'';if(g&&g!==grp){grp=g;items.push('-')}
      items.push({label:o.textContent,check:o.selected,act:()=>{if(s.value===o.value)return;s.value=o.value;s.dispatchEvent(new Event('change',{bubbles:true}))}})}
    openMenu(e.clientX,e.clientY,items)};
  fxin.addEventListener('pointerdown',e=>{if(e.button||!CXL.on())return;const cv=e.target.closest&&e.target.closest('canvas');if(!cv||!cv.clientWidth||!cv.clientHeight)return;const I=cxlInst(cv);if(!I)return;
    const sx=CRXTAB.w/cv.clientWidth,sy=CRXTAB.h/cv.clientHeight,x=e.offsetX*sx,y=e.offsetY*sy;for(const b of CRXTAB.r)if(x>=b[0]&&x<=b[2]&&y>=b[1]&&y<=b[3])return;
    const G=cxlGeo(CRXTAB.w,CRXTAB.h),harm=I.dview==='Harmonics';
    if(harm){if(y<G.top||y>G.top+G.hh+4)return}else if(x<G.mx-4||x>G.mx+G.Wd+4||y<G.top-4||y>G.top+G.mh+4)return;
    e.preventDefault();e.stopPropagation();let corner=-1;if(!harm)for(let i=0;i<4;i++){const X=G.x0+G.xw*(i&1),Y=G.y0+G.yh*(i>>1);if(Math.hypot(x-X,y-Y)<13)corner=i}
    const d=CXL.drag={k:harm?'h':'b',x0:e.clientX,y0:e.clientY,moved:false,undo:false,corner};
    const mv=ev=>{if(!d.moved&&Math.hypot(ev.clientX-d.x0,ev.clientY-d.y0)<4)return;d.moved=true;if(!d.undo){d.undo=true;pushUndo()}cxlSet(I,cv,ev.offsetX*sx,ev.offsetY*sy)};
    const up=ev=>{cv.removeEventListener('pointermove',mv);cv.removeEventListener('pointerup',up);cv.removeEventListener('pointercancel',up);try{cv.releasePointerCapture(e.pointerId)}catch(x){}
      if(!d.moved&&ev.type==='pointerup'){if(d.corner>=0){CXL.drag=null;changed(false);cxlMenu(ev,cv,d.corner);return}
        if(!d.undo){d.undo=true;pushUndo()}cxlSet(I,cv,ev.offsetX*sx,ev.offsetY*sy)}
      CXL.drag=null;changed(false)};
    try{cv.setPointerCapture(e.pointerId)}catch(x){}cv.addEventListener('pointermove',mv);cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',up);changed(false)},true);
  document.head.insertAdjacentHTML('beforeend','<style id="cxlCss">.dev:has(canvas[data-pho="cortex"]) .phicol:has(>[data-ps="Pitch"]):has(>[data-ps="Tone"]){display:flex;flex-direction:column;gap:6px;align-items:stretch}'
    +'.phid canvas.phiviz[data-pho="cortex"]{cursor:pointer;touch-action:none}'
    +'.phid .cxm.cxl .cxmg{display:grid;grid-template-columns:minmax(0,1fr) auto;gap:4px 6px;min-width:214px;max-width:250px}.phid .cxm.cxl .cxmb{display:contents}'
    +'.phid .cxm.cxl .cxmg>label:nth-of-type(1){grid-column:1/3;order:1}.phid .cxm.cxl [data-cxm=listen]{grid-column:1/3;order:2;height:28px;min-height:28px;font-size:12px;font-weight:700;flex:none}'
    +'.phid .cxm.cxl [data-cxm=listen].on{background:color-mix(in srgb,#ff7ab6 26%,transparent);border-color:color-mix(in srgb,#ff7ab6 70%,transparent);color:#ffd0e6}'
    +'.phid .cxm.cxl .cxmm{grid-column:1/3;order:3}.phid .cxm.cxl .cxms{grid-column:1/3;order:4;min-height:12px}'
    +'.phid .cxm.cxl .cxmg>label:nth-of-type(2){grid-column:1;order:5}.phid .cxm.cxl [data-cxm=test]{grid-column:2;order:5;align-self:end;flex:none;padding:0 10px}</style>');
  window.CXL_HOOKS={geo:cxlGeo,state:()=>CXL};
}catch(e){console.warn('task CXL',e)}
/* ===== end task CXL ===== */
