/* ===== task ASM (10 Dec 2026, Ilja): fewer automation dots, bent lines, and the pencil on every automation lane.
   Simplifier: greedy "longest segment that fits" with the lanes' own bend per segment (c, crvF; 421Thalamus reads the same c), so
   no format or engine change. From each kept point the next kept point is the furthest one where one bent segment stays inside the
   tolerance at every original point (and inside the old bends); jumps are kept. Runs (1) 0.7 s after a recorded knob gesture on the
   part just recorded (UI.asmRec=false = off), (2) in the Automation editor (pencil on parameter lanes: shapes + Simplify with an
   Amount and a preview), (3) on the clip Envelope editor's sine, swell and ramp shapes. Amount a: tolerance 0.001*100^(a/100) of the
   knob's range (50 = 1%). Report: /mnt/project-files/research/reports/automation-simplify.md. Names: asm prefix, ASM. ===== */
const ASM={w:null,rec:new Map(),cur:null};
const asmTol=a=>.001*Math.pow(100,clamp(+a,0,100)/100);
function asmErr(S,i,j,c){const a=S[i],z=S[j],d=z.b-a.b,dv=z.v-a.v;let m=0,w=i;if(d<=1e-9)return[0,i];for(let k=i+1;k<j;k++){const e=Math.abs(a.v+dv*crvF((S[k].b-a.b)/d,c)-S[k].v);if(e>m){m=e;w=k}}return[m,w]}
function asmSeg(S,i,j,tol){const r0=asmErr(S,i,j,0);if(r0[0]<=tol||Math.abs(S[j].v-S[i].v)<1e-6)return{c:0,e:r0[0]};
  let lo=-1,hi=1;const g=.618034,f=c=>asmErr(S,i,j,c)[0];let x1=hi-g*(hi-lo),x2=lo+g*(hi-lo),f1=f(x1),f2=f(x2);
  for(let n=0;n<22;n++){if(f1<f2){hi=x2;x2=x1;f2=f1;x1=hi-g*(hi-lo);f1=f(x1)}else{lo=x1;x1=x2;f1=f2;x2=lo+g*(hi-lo);f2=f(x2)}}
  const c=Math.round((lo+hi)*500)/1000,e=f(c);return e<r0[0]?{c,e}:{c:0,e:r0[0]}}
/* P sorted by b; returns new points (first and last keep their place and value) */
function asmFit(P,tol){if(!P||P.length<3)return(P||[]).map(q=>({...q}));const S=[],K=[];
  for(let i=0;i<P.length;i++){const q=P[i],z=P[i+1];S.push({b:q.b,v:q.v});K.push(1);if(q.c&&z&&z.b-q.b>1e-9)for(const t of[.25,.5,.75]){S.push({b:q.b+(z.b-q.b)*t,v:q.v+(z.v-q.v)*crvF(t,q.c)});K.push(0)}}
  const keep=new Set([0,S.length-1]);for(let i=1;i<S.length;i++)if(S[i].b-S[i-1].b<1e-7){keep.add(i-1);keep.add(i)}
  for(let i=3000;i<S.length-1;i+=3000){let j=i;while(j<S.length-1&&!K[j])j++;keep.add(j)}
  const F=[...keep].sort((a,z)=>a-z),out=[];
  for(let f=0;f<F.length-1;f++){let i=F[f];const end=F[f+1];
    while(i<end){let good=i+1,gr=asmSeg(S,i,good,tol),step=1,bad=-1;
      for(;;){let j=Math.min(end,good+step);while(j<end&&!K[j])j++;if(j<=good)break;const r=asmSeg(S,i,j,tol);if(r.e<=tol){good=j;gr=r;if(j===end)break;step*=2}else{bad=j;break}}
      if(bad>0){let lo=good,hi=bad;while(hi-lo>1){let m=(lo+hi)>>1;while(m<hi&&!K[m])m++;if(m>=hi)break;const r=asmSeg(S,i,m,tol);if(r.e<=tol){lo=m;gr=r}else hi=m}good=lo}
      const q={b:S[i].b,v:S[i].v};if(gr.c)q.c=gr.c;out.push(q);i=good}}
  const L=P[P.length-1];out.push({b:L.b,v:L.v,...(L.c?{c:L.c}:{})});return out}
/* simplify a lane between a and b in place; the points just outside are kept as fixed ends, so nothing outside moves */
function asmLane(id,a,b,tol){const L=S.pauto&&S.pauto[id];if(!L||L.length<3)return{n0:L?L.length:0,n1:L?L.length:0};const e=1e-6;
  let i0=L.findIndex(q=>q.b>=a-e);if(i0<0)return{n0:L.length,n1:L.length};let i1=i0;while(i1+1<L.length&&L[i1+1].b<=b+e)i1++;
  i0=Math.max(0,i0-1);i1=Math.min(L.length-1,i1+1);if(i1-i0<2)return{n0:L.length,n1:L.length};
  const R=asmFit(L.slice(i0,i1+1),tol),n0=L.length;L.splice(i0,i1-i0+1,...R);const t=paOwner(id);uvATouch('p:'+id,t);dirty=true;return{n0,n1:L.length}}
/* (1) after a recorded gesture */
{const _p=paRec;paRec=function(id,n,now){const r=_p.apply(this,arguments);try{if(UI.asmRec!==false){const b=curDisp();let s=ASM.rec.get(id);if(!s){s={a:b,b,tm:0};ASM.rec.set(id,s)}s.a=Math.min(s.a,b);s.b=Math.max(s.b,b);clearTimeout(s.tm);
  s.tm=setTimeout(()=>{ASM.rec.delete(id);try{const r2=asmLane(id,s.a,s.b,asmTol(UI.asmAmt??50));if(r2.n1<r2.n0){changed(false);if(ASM.w&&ASM.w.id===id)asmRender()}}catch(e){console.error('task ASM rec',e)}},700)}}catch(e){console.error('task ASM',e)}return r};try{Object.defineProperty(paRec,'name',{value:'paRec'})}catch(e){}}
/* (3) the clip Envelope editor's smooth shapes come out as few bent points */
{const _g=envGen;envGen=function(c,k,o){const r=_g.apply(this,arguments);try{if(UI.asmShape!==false&&o&&/^(sine|swell|ramp_up|ramp_down)$/.test(o.shape)&&c.env&&c.env[k]&&c.env[k].length>2)c.env[k]=asmFit(c.env[k],.004)}catch(e){console.error('task ASM shape',e)}return r}}
/* (2) the Automation editor for parameter lanes */
function asmRanges(t,id){const o=[],L=(S.pauto&&S.pauto[id])||[];
  if(typeof SELR!=='undefined'&&SELR&&SELR.b1-SELR.b0>1e-6)o.push({k:'sel',n:'Selection',a:SELR.b0,b:SELR.b1});
  const c=t&&((t.clips||[]).find(q=>q.id===selC)||(t.clips||[]).find(q=>pos>=q.start&&pos<q.start+q.len)||(t.clips||[])[0]);if(c)o.push({k:'clip',n:'Clip',a:c.start,b:c.start+c.len});
  if(S.loopRange&&S.loopRange.b-S.loopRange.a>1e-6)o.push({k:'loop',n:'Loop',a:S.loopRange.a,b:S.loopRange.b});
  if(L.length>1)o.push({k:'all',n:'Whole lane',a:L[0].b,b:L[L.length-1].b});
  if(!o.length){const p=(barPos(0).len||4),a=Math.floor(pos/p)*p;o.push({k:'bars',n:'4 bars',a,b:a+4*p})}return o}
function asmRange(){const W=ASM.w,R=asmRanges(W.t,W.id);return R.find(r=>r.k===W.rk)||R[0]}
const asmBar=b=>{try{const p=barPos(b);return(p.bar+1)+(p.beat?'.'+(p.beat+1):'')}catch(e){return(+b).toFixed(1)}};
function asmOpen(t,id,x,y){ASM.w={t,id,rk:null,o:{shape:'sine',depth:60,center:.5,rate:1,phase:0,curve:0},prev:null};
  const w=fwin('asmWin','Automation editor',{x:220,y:110,w:400,h:560},()=>{ASM.w=null});w.style.zIndex=++FWZ;asmRender();
  if(x!=null)requestAnimationFrame(()=>{const z=ZOOM||1,b=w.getBoundingClientRect();let X=x,Y=y+10;if(X+b.width>innerWidth-8)X=innerWidth-8-b.width;if(Y+b.height>innerHeight-8)Y=Math.max(8,y-10-b.height);w.style.left=Math.max(8,X)/z+'px';w.style.top=Y/z+'px'})}
function asmRender(){const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W)return;const{o,id}=W,R=asmRanges(W.t,id),r=asmRange();W.rk=r.k;const amt=UI.asmAmt??50,col=dsAutoCol('p:'+id);
  w.querySelector('.fwt').textContent='Automation editor · '+paLabel(id);
  const per=/sine|tri|square|saw|steps/.test(o.shape),RATES=[[.25,'1/4'],[.5,'1/2'],[1,'1'],[2,'2'],[4,'4'],[8,'8']];
  const rg=(key,l,mn,mx,st,v,u)=>`<label class="a2r"><span>${l}</span><input type="range" data-ag="${key}" min="${mn}" max="${mx}" step="${st}" value="${v}"><output>${v}${u}</output></label>`;
  w.querySelector('.fwb').innerHTML=`<div class="asmw" style="--ec:${col}">
   <div class="asmrr"><div class="seg">${R.map(q=>`<button data-ar="${q.k}" class="${q.k===r.k?'on':''}">${q.n}</button>`).join('')}</div><small>bars ${asmBar(r.a)} to ${asmBar(r.b)}</small></div>
   <canvas class="asmcv"></canvas><div class="asmcnt"></div>
   <h5>Shape</h5><div class="evsh">${Object.entries(ENVSH).map(([q,n])=>`<button data-as="${q}" class="${o.shape===q?'on':''}" title="${n}"><svg viewBox="0 0 16 16"><path d="${ESHG[q]}" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg><span>${n.replace(/ \(.*\)| LFO/g,'')}</span></button>`).join('')}</div>
   ${rg('depth','Depth',0,100,1,o.depth,'%')}${rg('center','Centre',0,100,1,Math.round(o.center*100),'%')}
   ${per?`<div class="a2r"><span>Cycles per bar</span><div class="seg">${RATES.map(([v,l])=>`<button data-at="${v}" class="${Math.abs(o.rate-v)<1e-3?'on':''}">${l}</button>`).join('')}</div></div>${rg('phase','Phase',0,360,1,o.phase,'°')}`:''}${rg('curve','Curve',-50,50,1,o.curve,'')}
   <div class="evbtn"><button class="pri" data-aa="draw">Draw into the range</button></div>
   <h5>Simplify</h5>${rg('amt','Amount',0,100,1,amt,'')}
   <div class="evbtn"><button class="pri" data-aa="simp">Simplify the range</button><label class="chk" title="After you record a knob move, its dots are simplified with this amount"><input type="checkbox" data-aa="rec"${UI.asmRec!==false?' checked':''}> After recording</label></div>
   <p class="evh">Fewer dots, bent lines: the line stays within ${(asmTol(amt)*100).toFixed(amt<30?2:1)}% of the knob's range. Undo brings the old dots back.</p></div>`;
  asmPreview()}
function asmPreview(){const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W)return;const cv=w.querySelector('.asmcv');if(!cv)return;const r=asmRange(),L=(S.pauto&&S.pauto[W.id])||[],e=1e-6;
  const P=L.filter(q=>q.b>=r.a-e&&q.b<=r.b+e),tol=asmTol(UI.asmAmt??50),Q=P.length>2?asmFit(P,tol):P,col=dsAutoCol('p:'+W.id);W.prev={n0:P.length,n1:Q.length};
  const{g,w:Wd,h:H}=fit(cv),bx=b=>4+(b-r.a)/Math.max(1e-9,r.b-r.a)*(Wd-8),vy=v=>H-4-v*(H-8);g.fillStyle='#0b0c10';g.fillRect(0,0,Wd,H);
  g.strokeStyle='rgba(255,255,255,.06)';for(let i=1;i<4;i++){g.beginPath();g.moveTo(0,Math.round(H*i/4)+.5);g.lineTo(Wd,Math.round(H*i/4)+.5);g.stroke()}
  if(P.length){g.fillStyle='rgba(255,255,255,.28)';for(const q of P){g.fillRect(bx(q.b)-1,vy(q.v)-1,2,2)}
    g.beginPath();g.moveTo(bx(r.a),vy(envAt(L,r.a,.5)));envTrace(g,Q,bx,vy);g.lineTo(bx(r.b),vy(envAt(L,r.b,.5)));g.strokeStyle=col;g.lineWidth=1.6;g.stroke();
    g.fillStyle=col;for(const q of Q){g.beginPath();g.arc(bx(q.b),vy(q.v),3,0,7);g.fill()}}
  const c=w.querySelector('.asmcnt');if(c)c.textContent=P.length?(P.length+' dots in the range'+(Q.length<P.length?', '+Q.length+' after Simplify':', already simple')):'No dots in the range yet: draw a shape below.'}
function asmDraw(push){const W=ASM.w;if(!W)return;const r=asmRange(),len=r.b-r.a;if(len<=1e-6)return;const px={start:r.a,len,env:{}};envGen(px,'x',W.o);let P=(px.env.x||[]).map(q=>({...q}));
  if(!P.length)return;if(push!==false)pushUndo();uvAPut(W.id,r.a,len,P,uvADef(W.id));const t=paOwner(W.id)||W.t;if(t){t.lanes=t.lanes||[];if(!t.lanes.includes('p:'+W.id)){t.lanes.push('p:'+W.id);renderHeaders()}}
  uvATouch('p:'+W.id,t);dirty=true;changed(false);asmPreview()}
function asmLive(){const W=ASM.w;if(!W)return;if(!W.pushed){pushUndo();W.pushed=1;setTimeout(()=>ASM.w&&(ASM.w.pushed=0),800)}asmDraw(false)}
document.addEventListener('click',e=>{const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W||!w.contains(e.target))return;const b=e.target.closest('[data-ar],[data-as],[data-at],[data-aa]');if(!b)return;const d=b.dataset;
  if(d.ar){W.rk=d.ar;asmRender();return}if(d.as){W.o.shape=d.as;asmRender();asmDraw();return}if(d.at){W.o.rate=+d.at;asmRender();asmLive();return}
  if(d.aa==='draw'){asmDraw();toast('Drawn into bars '+asmBar(asmRange().a)+' to '+asmBar(asmRange().b)+'. Undo brings the old line back.');return}
  if(d.aa==='simp'){const r=asmRange();pushUndo();const x=asmLane(W.id,r.a,r.b,asmTol(UI.asmAmt??50));changed(false);asmPreview();toast(x.n1<x.n0?'Simplified: '+(x.n0-x.n1)+' dots fewer on '+paLabel(W.id)+'.':'Already as simple as this amount allows.');return}});
document.addEventListener('change',e=>{const w=document.getElementById('asmWin');if(!w||!ASM.w||!w.contains(e.target))return;if(e.target.dataset.aa==='rec'){UI.asmRec=e.target.checked;saveUI()}});
document.addEventListener('input',e=>{const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W||!w.contains(e.target)||!e.target.dataset.ag)return;const k=e.target.dataset.ag,v=+e.target.value,o=e.target.parentElement.querySelector('output');if(o)o.textContent=v+o.textContent.replace(/^-?[\d.]+/,'');
  if(k==='amt'){UI.asmAmt=v;clearTimeout(ASM.sv);ASM.sv=setTimeout(saveUI,400);asmPreview();const p=w.querySelector('.evh');if(p)p.textContent=`Fewer dots, bent lines: the line stays within ${(asmTol(v)*100).toFixed(v<30?2:1)}% of the knob's range. Undo brings the old dots back.`;return}
  W.o[k]=k==='center'?v/100:v;asmLive()});
/* the pencil on every parameter lane (clip envelope lanes already have one) */
function asmPencils(){try{for(const h of hdrin.querySelectorAll('.lhd[data-ek^="p:"]')){if(h.querySelector('[data-la="ed"]'))continue;const bt=document.createElement('button');bt.dataset.la='ed';bt.title='Automation editor: shapes, waves and Simplify';
  bt.innerHTML='<svg viewBox="0 0 16 16"><path d="M3 13l1-3.5L11 2.5l2.5 2.5L6.5 12z" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/></svg>';const on=h.querySelector('[data-la="on"],[data-la="x"]');h.insertBefore(bt,on||null)}}catch(e){console.error('task ASM pencil',e)}}
/* headers are built in more than one place (and some in a later frame), so the pencils follow the header list's changes */
{let q=false;new MutationObserver(()=>{if(q)return;q=true;queueMicrotask(()=>{q=false;asmPencils()})}).observe(hdrin,{childList:true,subtree:true})}
hdrin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.lhd[data-ek^="p:"] [data-la="ed"]');if(!b)return;e.stopImmediatePropagation();const h=b.closest('.lhd'),t=S.tracks.find(q=>q.id===h.dataset.id);asmOpen(t,h.dataset.ek.slice(2),e.clientX,e.clientY)},true);
try{asmPencils()}catch(e){}
try{SCA.push({id:'auto.simplify',g:'edit',l:'Simplify automation (fewer dots, bent lines) on the selected lane',d:'',ic:'M3 15C7 15 8 5 17 5',run:()=>{for(const t of S.tracks)for(const k of(t.lanes||[]))if(k.startsWith('p:')&&(S.pauto[k.slice(2)]||[]).length>2){asmOpen(t,k.slice(2));return true}toast('Open a parameter lane with dots first.');return false}});SCM.set('auto.simplify',SCA[SCA.length-1])}catch(e){}
{const st=document.createElement('style');st.textContent='#asmWin .fwb{overflow:auto}#asmWin .asmw{display:flex;flex-direction:column;gap:7px;padding:10px 12px 12px}#asmWin h5{margin:6px 0 0}#asmWin .asmrr{display:flex;align-items:center;gap:8px;flex-wrap:wrap}#asmWin .asmrr small{color:#9aa0ac}#asmWin .asmcv{width:100%;height:96px;border-radius:8px;display:block}#asmWin .asmcnt{font-size:var(--fs1);color:#c9ccd4;min-height:1.2em}#asmWin .evbtn{display:flex;align-items:center;gap:10px}#asmWin .a2r .seg{grid-column:2/4}';document.head.appendChild(st)}
window.ASM_T={fit:asmFit,lane:asmLane,tol:asmTol,open:asmOpen};
/* ===== end of task ASM ===== */
