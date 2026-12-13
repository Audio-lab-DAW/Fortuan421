#!/usr/bin/env python3
# task PRV (Ilja, 13 Dec 2026): a calmer piano roll while quantizing, velocity views and a first wave ghost.
# 1. Quantize ghost: one quiet, dashed, grey outline per note under the notes (where it was played, or where it will
#    land when nothing has moved yet). No colours, no arrows or ticks, never the yellow of the selection.
# 2. Velocity view menu at the bottom left of the velocity lane (UI.prvV lane look: tabs, lines, stems, heat;
#    UI.prvN notes: plain, brightness, level line, heat colour). Saved with the other settings.
# 3. Wave ghost (UI.prvW off/behind/in, off by default): the clip's track rendered once with renderMix's fast mode
#    (no effects, 22.05 kHz) after 0.45 s of rest, peaks kept, drawn as one filled path. No loop, no canvas, no render
#    while playing, off in Lightest and Live light (orxLite). UI.prvWx=false switches it off for good.
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
if 'task PRV' in s:
    print('already applied');raise SystemExit
# CSS
rep("#prLane{position:absolute;","#prvSel{position:absolute;z-index:6;width:50px;height:20px;padding:0 2px;font:var(--fw6) var(--fs1)/12px var(--ffu);background:rgba(10,11,15,.9);border:1px solid rgba(255,255,255,.14);border-radius:5px;color:#e6e8ee}/* task PRV */\n#prLane{position:absolute;")
# notes
rep("else if(DQ.on)dsP2Note(g,n,x,y,nw,t.color);else{g.globalAlpha=.45+.55*n.v;g.fillStyle=t.color;const B=lfPx(g,x,y+1,nw,PR.rh-2);rr(g,B.x,B.y,B.w,B.h,2);g.fill();g.globalAlpha=1}",
    "else prvNote(g,n,x,y,nw,t.color,DQ.on);/* task PRV */")
# ghost under the notes
rep("pqzView(g,c);/* task PQZ 4 */dsP1Labels(g,DQ,w);","dsP1Labels(g,DQ,w);")
rep("g.globalAlpha=1}\n  g.font='10px Inter,system-ui,sans-serif';\n  for(const n of c.notes){const x=KEYW+(n.s-PR.x)*PR.ppb",
    "g.globalAlpha=1}\n  prvWaveBehind(g,c,t,w,gh);pqzView(g,c);/* task PRV: wave ghost and quantize ghost sit under the notes */\n  g.font='10px Inter,system-ui,sans-serif';\n  for(const n of c.notes){const x=KEYW+(n.s-PR.x)*PR.ppb")
# while quantizing, the out-of-scale amber outlines and their label rest (one less dashed outline that reads like a selection)
rep("if(DQ.on)dsP1Out(g,DQ,n,x,y,nw)}","if(DQ.on&&!PQZ.vis)dsP1Out(g,DQ,n,x,y,nw)}")
# velocity lane
rep("if(DQ.on)dsP2Vel(g,c,t,w,h,gh);else for(const n of c.notes){","if(prvVel(g,c,t,w,h,gh)){}/* task PRV */else if(DQ.on)dsP2Vel(g,c,t,w,h,gh);else for(const n of c.notes){")
rep("prLaneUI();prLanePos(gh);","prLaneUI();prLanePos(gh);prvUI(gh);")
# the quantize view, redone
i=s.index("function pqzView(g,c){");j=s.index("\nconst PQZNF=",i)
s=s[:i]+r"""function pqzView(g,c){const ae=document.activeElement,live=!!(ae&&ae.closest&&ae.closest('#prQl'));if(!(PQZ.vis&&PQZ.o.st)&&!live)return;
  /* task PRV (Ilja, 13 Dec): one quiet ghost per note, drawn under the notes: a dashed grey outline where the note was played,
     or, before anything moved, where it will land. No colours, arrows or ticks, so it never reads as a selection. */
  let ns,plan=null;if(live)ns=c.notes.filter(n=>n.qo);else{const T=pqzTargets();if(!T||T.o.c!==c||!T.ns.length)return;ns=T.ns;let a=0;for(let i=0;i<ns.length;i++)a+=pqzBase(ns[i])*(i+1);
    const sig=JSON.stringify(PQZ.o)+'|'+PR.snap+'|'+c.id+'|'+ns.length+'|'+S.bpm+'|'+a.toFixed(5);if(PQZ.vs!==sig){PQZ.vs=sig;PQZ.vp=pqzPlan(ns)}plan=PQZ.vp}
  const tgt=new Map();if(plan)for(const q of plan)if(!q.skip&&Math.abs(q.df)>1e-4)for(const n of q.x.ns)tgt.set(n,pqzBase(n)+q.df);
  g.save();g.strokeStyle='rgba(236,236,241,.6)';g.fillStyle='rgba(236,236,241,.09)';g.lineWidth=1;g.setLineDash([3,3]);const r=Math.max(1,PR.rh-3);
  for(const n of ns){const b=pqzBase(n);let gb=null,l=n.l;if(Math.abs(n.s-b)*PR.ppb>=1){gb=b;l=n.l+(n.ql||0)}else if(tgt.has(n)&&Math.abs(tgt.get(n)-n.s)*PR.ppb>=1)gb=tgt.get(n);if(gb==null)continue;
    const x=Math.round(KEYW+(gb-PR.x)*PR.ppb)+.5,nw=Math.max(3,l*PR.ppb-1);if(x+nw<KEYW)continue;rr(g,x,py(n.p)+1.5,nw-1,r,2);g.fill();g.stroke()}
  g.setLineDash([]);g.restore()}
/* ===== task PRV: velocity views and the wave ghost ===== */
const PRVO=[['v','Velocity lane',[['tabs','Tabs'],['lines','Lines'],['stems','Stems'],['heat','Heat']]],['n','Notes show velocity',[['plain','Plain'],['bright','Brightness'],['level','Level line'],['heat','Heat colour']]],['w','Wave ghost',[['off','Off'],['behind','Behind the notes'],['in','Inside the notes']]]],
  PRVK={v:'prvV',n:'prvN',w:'prvW'},PRVD={v:'tabs',n:'plain',w:'off'},PRVH=[],PRVW={key:'',want:'',pk:null,busy:false,tm:0,on:false,cur:false,mode:'off'};
function prvVal(k){return UI[PRVK[k]]||PRVD[k]}
function prvHeat(v){const i=Math.max(0,Math.min(127,Math.round(v*127)));return PRVH[i]||(PRVH[i]='hsl('+Math.round(225-220*i/127)+',80%,'+Math.round(48+12*i/127)+'%)')}
function prvFill(s){s.innerHTML=PRVO.map(([k,l,a])=>'<optgroup label="'+l+'">'+a.map(([v,t])=>'<option value="'+k+':'+v+'">'+(k==='v'?'':(prvVal(k)===v?'✓ ':' '))+t+'</option>').join('')+'</optgroup>').join('');s.value='v:'+prvVal('v')}
function prvUI(gh){let s=document.getElementById('prvSel');if(!s){s=document.createElement('select');s.id='prvSel';s.title='How velocity is shown: the lane, the notes, and the wave ghost';prvFill(s);
    s.onchange=()=>{const[k,v]=s.value.split(':');UI[PRVK[k]]=v;saveUIq();prvFill(s);PRVW.key='';PRVW.want='';dirty=true;prc.focus&&prc.focus()};prc.parentElement.appendChild(s)}
  const top=(prc.offsetTop+gh+Math.max(4,VELH-25))+'px',left=(prc.offsetLeft+3)+'px';if(s.style.top!==top)s.style.top=top;if(s.style.left!==left)s.style.left=left;if(s.value!=='v:'+prvVal('v'))s.value='v:'+prvVal('v')}
function prvNote(g,n,x,y,nw,col,dq){const m=prvVal('n');if(m==='heat')col=prvHeat(n.v);
  if(dq){if(m==='bright')g.globalAlpha=.28+.72*n.v;dsP2Note(g,n,x,y,nw,col)}else{g.globalAlpha=m==='bright'?.28+.72*n.v:.45+.55*n.v;g.fillStyle=col;const B=lfPx(g,x,y+1,nw,PR.rh-2);rr(g,B.x,B.y,B.w,B.h,2);g.fill()}g.globalAlpha=1;
  if(PRVW.cur&&PRVW.mode==='in')prvWaveIn(g,x,y,nw);
  if(m==='level'&&PR.rh>=8&&nw>=6){const yy=Math.round(y+PR.rh-4);g.fillStyle='rgba(0,0,0,.55)';g.fillRect(x+2,yy,nw-4,2);g.fillStyle='rgba(255,255,255,.9)';g.fillRect(x+2,yy,Math.max(1,(nw-4)*n.v),2)}}
function prvVel(g,c,t,w,h,gh){const m=prvVal('v');if(m==='tabs')return false;const H=VELH-12,sel=lkT().sel,bot=h-4;
  for(const n of c.notes){const x=KEYW+(n.s-PR.x)*PR.ppb+1,bw=Math.max(3,n.l*PR.ppb-3);if(x>w||x+bw<KEYW)continue;const top=Math.round(gh+6+(1-n.v)*H),a=n.m?.35:1;
    g.globalAlpha=a;g.fillStyle=m==='heat'?prvHeat(n.v):n.sel?sel:t.color;
    if(m==='lines'){g.fillRect(x,top-1,bw,2);g.globalAlpha=a*.35;g.fillRect(x,top+1,1,bot-top-1)}
    else if(m==='stems'){g.fillRect(x,top,1.5,bot-top);g.beginPath();g.arc(x+.75,top,3,0,7);g.fill()}
    else{g.globalAlpha=a*.85;g.fillRect(x,top,bw,bot-top);if(n.sel){g.globalAlpha=a;g.strokeStyle=sel;g.lineWidth=1;g.strokeRect(x+.5,top+.5,bw-1,Math.max(0,bot-top-1))}}}
  g.globalAlpha=1;return true}
function prvWaveSig(t,c){let a=0;for(const n of c.notes)a=(a*31+Math.round(n.s*960)*7+n.p*131+Math.round(n.l*960)*3+Math.round(n.v*127)+(n.m?1:0))%2147483647;
  let q=0;const I=t.inst||{};for(const k in I){const v=I[k];if(typeof v==='number')q+=v*(k.length+1);else if(typeof v==='string')q+=v.length*(k.length+3)}
  return c.id+'|'+c.start+'|'+c.off+'|'+c.len+'|'+S.bpm+'|'+a+'|'+q.toFixed(4)+'|'+(t.fx||[]).length}
function prvWaveTick(t,c){PRVW.mode=prvVal('w');PRVW.on=PRVW.mode!=='off'&&UI.prvWx!==false&&!orxLite()&&!!t.inst&&!!c.notes;PRVW.cur=PRVW.on&&!!PRVW.pk&&PRVW.cid===c.id;if(!PRVW.on)return;
  const s=prvWaveSig(t,c);if(s===PRVW.key||s===PRVW.want)return;PRVW.want=s;clearTimeout(PRVW.tm);PRVW.tm=setTimeout(()=>prvWaveRun(t.id,c.id),450)}
async function prvWaveRun(tid,cid){if(!PR.open)return;if(PRVW.busy||play.on){clearTimeout(PRVW.tm);PRVW.tm=setTimeout(()=>prvWaveRun(tid,cid),play.on?1500:300);return}
  const o=prClip();if(!o||o.c.id!==cid||o.t.id!==tid)return;const s=prvWaveSig(o.t,o.c),c=o.c;PRVW.busy=true;
  try{const sr=22050,buf=await renderMix(sr,c.start,c.start+c.len,.5,false,tid,true),L=buf.getChannelData(0),R=buf.numberOfChannels>1?buf.getChannelData(1):L,hop=64,N=Math.ceil(L.length/hop),pk=new Float32Array(N);let mx=1e-6;
    for(let i=0;i<N;i++){let m=0;const e=Math.min(L.length,(i+1)*hop);for(let j=i*hop;j<e;j++){const v=Math.abs(L[j])+Math.abs(R[j]);if(v>m)m=v}pk[i]=m;if(m>mx)mx=m}
    for(let i=0;i<N;i++)pk[i]=Math.sqrt(pk[i]/mx);/* a gentle curve, so quiet tails still show */
    Object.assign(PRVW,{pk,hop:hop/sr,cid,off:c.off,spb:60/S.bpm,key:s})}catch(e){console.warn('AudioLab wave ghost',e);PRVW.key=s}finally{PRVW.busy=false;dirty=true}}
function prvPk(xa,xb){const P=PRVW.pk,f=x=>((PR.x+(x-KEYW)/PR.ppb-PRVW.off)*PRVW.spb)/PRVW.hop;let i0=Math.max(0,Math.floor(f(xa))),i1=Math.min(P.length,Math.ceil(f(xb)));if(i1<=i0)i1=Math.min(P.length,i0+1);let m=0;for(let i=i0;i<i1;i++)if(P[i]>m)m=P[i];return m}
function prvWaveBehind(g,c,t,w,gh){prvWaveTick(t,c);if(!PRVW.cur||PRVW.mode!=='behind')return;const mid=PRUL+(gh-PRUL)/2,A=(gh-PRUL)*.42,x0=Math.max(KEYW,Math.floor(KEYW+(c.off-PR.x)*PR.ppb)),x1=Math.min(w,Math.ceil(KEYW+(c.off+c.len-PR.x)*PR.ppb));
  g.save();g.globalAlpha=.13;g.fillStyle=t.color;g.beginPath();for(let x=x0;x<x1;x+=2){const a=prvPk(x,x+2)*A;if(a>.3)g.rect(x,mid-a,2,a*2)}g.fill();g.restore()}
function prvWaveIn(g,x,y,nw){if(PR.rh<8||nw<4)return;const mid=y+PR.rh/2,A=(PR.rh-5)/2,x0=Math.max(KEYW,Math.ceil(x+1)),x1=x+nw-1;g.fillStyle='rgba(0,0,0,.32)';g.beginPath();for(let xx=x0;xx<x1;xx++){const a=prvPk(xx,xx+1)*A;if(a>.3)g.rect(xx,mid-a,1,a*2)}g.fill()}
/* ===== end of task PRV ===== */"""+s[j:]
open(p,'w',encoding='utf-8').write(s);print('ok')
