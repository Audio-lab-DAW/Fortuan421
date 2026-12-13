#!/usr/bin/env python3
# task PRV 5 (Ilja, 13 Dec 2026 06:17): the wave ghost gets its own menu, a wave button next to the velocity menu at the bottom
# left (what changes the view lives there). Modes: Off, Behind the notes (one band, with a see-through slider), Behind each note
# (a small wave projected behind every note, same slider), Inside the notes (loudness bars rising from the note's bottom, linear,
# so loud and soft read clearly). The menu is a small popover; nothing runs while it is closed.
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
if 'task PRV 5' in s:
    print('already applied');raise SystemExit
rep("#prvHideB,#prvShowB{position:absolute;","#prvHideB,#prvShowB,#prvWvB{position:absolute;")
rep("#prvHideB svg,#prvShowB svg{","#prvHideB svg,#prvShowB svg,#prvWvB svg{")
rep("#prvHideB:hover,#prvShowB:hover{","#prvHideB:hover,#prvShowB:hover,#prvWvB:hover{")
rep("#prvHideB{width:20px;padding:0}",
    "#prvHideB{width:20px;padding:0}#prvWvB{width:26px;padding:0}#prvWvB.on{color:#cfe0ff;border-color:rgba(var(--bl3,76,141,255),.5);background:color-mix(in srgb,rgb(var(--bl3,76,141,255)) 18%,rgba(10,11,15,.92))}#prvWvB[hidden],#prvWvP[hidden]{display:none}"
    "#prvWvP{position:absolute;z-index:30;width:188px;padding:6px;border-radius:9px;border:1px solid rgba(255,255,255,.14);background:rgba(16,17,22,.97);color:#dfe3ea;font:var(--fw5,500) var(--fs1) var(--ffu)}"
    "#prvWvP h5{margin:2px 4px 5px;font:var(--fw6) var(--fs1) var(--ffu);color:#8b8f9c;letter-spacing:.02em}"
    "#prvWvP button{display:flex;align-items:center;gap:6px;width:100%;height:22px;padding:0 6px;border:0;border-radius:6px;background:none;color:inherit;font:inherit;text-align:left;cursor:pointer}#prvWvP button:hover{background:rgba(255,255,255,.07)}"
    "#prvWvP button i{width:10px;font-style:normal;color:#9cc3ff}#prvWvP label{display:flex;align-items:center;gap:6px;margin:6px 6px 2px}#prvWvP label input{flex:1;min-width:0}#prvWvP label output{width:30px;text-align:right;color:#8b8f9c}/* task PRV 5 */")
# the wave group leaves the velocity menu
rep(",['w','Wave ghost',[['off','Off'],['behind','Behind the notes'],['in','Inside the notes']]]]","]")
rep("s.title='How velocity is shown: the lane, the notes, and the wave ghost'","s.title='How velocity is shown: in the lane and on the notes'")
# the wave button: beside the arrow over the lane, beside the Velocity button when the lane is hidden
rep("  else{const T=(prc.offsetTop+gh+5)+'px';if(a.style.top!==T)a.style.top=T;if(a.style.left!==L)a.style.left=L}}",
    "  else{const T=(prc.offsetTop+gh+5)+'px';if(a.style.top!==T)a.style.top=T;if(a.style.left!==L)a.style.left=L}\n  prvWvBtn(hid?b:a,hid)}")
rep("function prvUI(gh){prvBtns(gh);","""const PRVWM=[['off','Off'],['behind','Behind the notes'],['each','Behind each note'],['in','Inside the notes']];
const PRVWI='<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" aria-hidden="true"><path d="M3 12h2M7 8v8M10 5v14M13 9v6M16 7v10M19 10v4M21 12h0"/></svg>';
function prvWvBtn(nb,hid){let b=document.getElementById('prvWvB');if(!b){b=document.createElement('button');b.id='prvWvB';b.type='button';b.title='Wave ghost: see how the clip sounds, with the notes';b.setAttribute('aria-label','Wave ghost');b.innerHTML=PRVWI;
    b.onclick=e=>{e.stopPropagation();prvWvOpen()};prc.parentElement.appendChild(b)}
  const on=prvVal('w')!=='off';if(b.classList.contains('on')!==on)b.classList.toggle('on',on);
  const k=(hid?'h':'s')+nb.style.top+nb.style.left;if(b._k===k)return;b._k=k;b.style.top=nb.style.top;b.style.left=(parseFloat(nb.style.left)+(hid?(nb.offsetWidth||80)+4:23))+'px'}
function prvWvDraw(P){const m=prvVal('w'),a=Math.round((UI.prvWa==null?.13:UI.prvWa)*100);
  P.innerHTML='<h5>Wave ghost</h5>'+PRVWM.map(([v,l])=>'<button type="button" data-prvw="'+v+'"><i>'+(m===v?'\\u2713':'')+'</i>'+l+'</button>').join('')+
    (m==='behind'||m==='each'?'<label title="How see-through the wave is">See-through<input type="range" min="4" max="45" step="1" value="'+a+'" data-prvwa><output>'+a+'%</output></label>':'')}
function prvWvOpen(){let P=document.getElementById('prvWvP');if(P&&!P.hidden){P.hidden=true;return}
  if(!P){P=document.createElement('div');P.id='prvWvP';P.setAttribute('role','menu');prc.parentElement.appendChild(P);
    P.addEventListener('click',e=>{const b=e.target.closest('[data-prvw]');if(!b)return;UI.prvW=b.dataset.prvw;saveUIq();PRVW.key='';PRVW.want='';dirty=true;prvWvDraw(P)});
    P.addEventListener('input',e=>{const r=e.target.closest('[data-prvwa]');if(!r)return;UI.prvWa=+r.value/100;const o=r.parentElement.querySelector('output');if(o)o.textContent=r.value+'%';saveUIq();dirty=true});
    document.addEventListener('pointerdown',e=>{const Q=document.getElementById('prvWvP');if(Q&&!Q.hidden&&!e.target.closest('#prvWvP,#prvWvB'))Q.hidden=true},true)}
  prvWvDraw(P);P.hidden=false;const b=document.getElementById('prvWvB');P.style.left=b.style.left;P.style.top=Math.max(4,parseFloat(b.style.top)-P.offsetHeight-6)+'px'}
function prvUI(gh){prvBtns(gh);""")
# linear peaks kept next to the gentle ones
rep("    for(let i=0;i<N;i++)pk[i]=Math.sqrt(pk[i]/mx);/* a gentle curve, so quiet tails still show */\n    Object.assign(PRVW,{pk,",
    "    const pkL=new Float32Array(N);for(let i=0;i<N;i++){pkL[i]=pk[i]/mx;pk[i]=Math.sqrt(pkL[i])}/* a gentle curve, so quiet tails still show; linear for loudness inside notes */\n    Object.assign(PRVW,{pk,pkL,")
rep("function prvPk(xa,xb){const P=PRVW.pk,","function prvPk(xa,xb,P){P=P||PRVW.pk;")
# behind: one band (slider) or a small wave behind every note
i=s.index("function prvWaveBehind(g,c,t,w,gh){");j=s.index("\n/* ===== end of task PRV ===== */",i)
s=s[:i]+r"""function prvWaveBehind(g,c,t,w,gh){prvWaveTick(t,c);if(!PRVW.cur||(PRVW.mode!=='behind'&&PRVW.mode!=='each'))return;const al=UI.prvWa==null?.13:UI.prvWa;
  g.save();g.globalAlpha=al;g.fillStyle=t.color;g.beginPath();
  if(PRVW.mode==='behind'){const mid=PRUL+(gh-PRUL)/2,A=(gh-PRUL)*.42,x0=Math.max(KEYW,Math.floor(KEYW+(c.off-PR.x)*PR.ppb)),x1=Math.min(w,Math.ceil(KEYW+(c.off+c.len-PR.x)*PR.ppb));
    for(let x=x0;x<x1;x+=2){const a=prvPk(x,x+2)*A;if(a>.3)g.rect(x,mid-a,2,a*2)}}
  else{/* task PRV 5: a small wave behind every note, from its start through its tail (up to half a beat, or the next note on its row) */
    const A=Math.max(4,PR.rh*1.25),nx=new Map(),ns=c.notes.filter(n=>!n.m).sort((a,b)=>a.s-b.s);for(const n of ns){const q=nx.get(n.p);if(q)q.e=n.s;const o={n,e:1e9};nx.set(n.p,o);n._prvo=o}
    for(const n of ns){const x0=Math.max(KEYW,Math.ceil(KEYW+(n.s-PR.x)*PR.ppb)),e=Math.min(n._prvo.e,n.s+n.l+.5),x1=Math.min(w,KEYW+(e-PR.x)*PR.ppb);delete n._prvo;if(x1<=KEYW||x0>=w)continue;const y=py(n.p);if(y>gh||y+PR.rh<PRUL)continue;const mid=y+PR.rh/2;
      for(let x=x0;x<x1;x++){const a=prvPk(x,x+1)*A*(.35+.65*n.v);if(a>.4)g.rect(x,mid-a,1,a*2)}}}
  g.fill();g.restore()}
function prvWaveIn(g,x,y,nw){if(PR.rh<8||nw<4)return;/* task PRV 5: loudness bars rising from the note's bottom, linear, so loud and soft read clearly */
  const bot=y+PR.rh-2,A=PR.rh-4,x0=Math.max(KEYW,Math.ceil(x+1)),x1=x+nw-1;g.fillStyle='rgba(0,0,0,.42)';g.beginPath();for(let xx=x0;xx<x1;xx++){const a=prvPk(xx,xx+1,PRVW.pkL)*A;if(a>.5)g.rect(xx,bot-a,1,a)}g.fill()}"""+s[j:]
# Live mode (PR 455): orxLite() already reads body.lvmL / fxmin; redraw when the LIVE button flips it
rep("function prvUI(gh){prvBtns(gh);","addEventListener('lvmchange',()=>{if(PR.open)dirty=true});\nfunction prvUI(gh){prvBtns(gh);")
open(p,'w',encoding='utf-8').write(s);print('ok')
