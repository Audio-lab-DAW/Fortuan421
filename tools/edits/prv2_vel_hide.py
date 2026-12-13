#!/usr/bin/env python3
# task PRV 2 (Ilja, 13 Dec 2026 06:09): an arrow at the top left of the piano roll's velocity lane hides the lane; a floating
# "Velocity" button (the look of the Devices button) brings it back. Saved as UI.prvHide. A hidden lane draws nothing.
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
if 'task PRV 2' in s:
    print('already applied');raise SystemExit
rep("#prvSel{position:absolute;",
    "#prvHideB,#prvShowB{position:absolute;z-index:6;display:flex;align-items:center;justify-content:center;gap:5px;height:19px;padding:0 4px;border-radius:6px;border:1px solid rgba(255,255,255,.09);background:rgba(255,255,255,.035);color:#cfd4de;font:var(--fw6) var(--fs1) var(--ffu);cursor:pointer}"
    "#prvHideB{width:20px;padding:0}#prvHideB svg,#prvShowB svg{width:13px;height:13px;flex:none}"
    "#prvShowB{padding:0 8px 0 7px;color:#cfe0ff;border-color:rgba(var(--bl3,76,141,255),.5);background:color-mix(in srgb,rgb(var(--bl3,76,141,255)) 18%,rgba(10,11,15,.92))}"
    "#prvHideB:hover,#prvShowB:hover{color:#fff;background:rgba(255,255,255,.1)}#prvHideB[hidden],#prvShowB[hidden]{display:none}/* task PRV 2 */\n#prvSel{position:absolute;")
rep("VELH=Math.min(velBase(),Math.max(32,prc.clientHeight-PRUL-60));","VELH=UI.prvHide?0:Math.min(velBase(),Math.max(32,prc.clientHeight-PRUL-60));/* task PRV 2: hidden lane */")
rep("  g.fillStyle='#0f0f12';g.fillRect(0,gh,w,VELH);","  if(UI.prvHide){prvUI(gh);return}/* task PRV 2: a hidden lane draws nothing */\n  g.fillStyle='#0f0f12';g.fillRect(0,gh,w,VELH);")
rep("if(Math.abs(y-gh)<5){pd={k:'velh',y0:y,v0:VELH};return}","if(!UI.prvHide&&Math.abs(y-gh)<5){pd={k:'velh',y0:y,v0:VELH};return}")
# prvUI: the arrow, the floating button, the menu only with the lane
rep("""function prvUI(gh){let s=document.getElementById('prvSel');""",
"""function prvHideSet(on){UI.prvHide=!!on;saveUIq();dirty=true;prc.focus&&prc.focus()}
function prvBtns(gh){const P=prc.parentElement,hid=!!UI.prvHide;let a=document.getElementById('prvHideB'),b=document.getElementById('prvShowB');
  if(!a){a=document.createElement('button');a.id='prvHideB';a.type='button';a.title='Hide the velocity lane';a.setAttribute('aria-label','Hide the velocity lane');a.innerHTML=DSHC(true);a.onclick=()=>prvHideSet(true);P.appendChild(a)}
  if(!b){b=document.createElement('button');b.id='prvShowB';b.type='button';b.title='Show the velocity lane';b.setAttribute('aria-label','Show the velocity lane');b.innerHTML=DSHC(false)+'<span>Velocity</span>';b.onclick=()=>prvHideSet(false);P.appendChild(b)}
  if(a.hidden!==hid)a.hidden=hid;if(b.hidden!==!hid)b.hidden=!hid;const sl=document.getElementById('prvSel'),sh=hid||VELH<50;if(sl&&sl.hidden!==sh)sl.hidden=sh;
  const L=(prc.offsetLeft+3)+'px';if(hid){const T=(prc.offsetTop+prc.clientHeight-25)+'px';if(b.style.top!==T)b.style.top=T;if(b.style.left!==L)b.style.left=L}
  else{const T=(prc.offsetTop+gh+5)+'px';if(a.style.top!==T)a.style.top=T;if(a.style.left!==L)a.style.left=L}}
function prvUI(gh){prvBtns(gh);if(UI.prvHide||VELH<50)return;let s=document.getElementById('prvSel');""")
open(p,'w',encoding='utf-8').write(s);print('ok')
# task PRV 3 (Ilja, 13 Dec 06:11-06:12): a selected note's velocity comes to the front and is lit (a soft halo in the selection
# light, static, no animation); velocities near it catch a faint edge of that light. One drawing for every lane look, tabs
# included (same look as dsP2Vel). Redrawn only when the piano roll redraws. UI.prvLx=false turns the light off.
s=open(p,encoding='utf-8').read()
rep("if(prvVel(g,c,t,w,h,gh)){}","if(prvVel(g,c,t,w,h,gh,DQ.on)){}")
i=s.index("function prvVel(g,c,t,w,h,gh){");j=s.index("\nfunction prvWaveSig(",i)
s=s[:i]+r"""function prvVel(g,c,t,w,h,gh,dq){const m=prvVal('v');if(m==='tabs'&&!dq)return false;const H=VELH-12,T=lkT(),sel=T.sel,s3=T.sel3||'245,200,76',bot=h-4,lit=UI.prvLx!==false;
  const L=[];for(const n of c.notes){const x=KEYW+(n.s-PR.x)*PR.ppb+1,bw=Math.max(3,n.l*PR.ppb-3);if(x>w||x+bw<KEYW)continue;L.push({n,x,bw,top:Math.round(gh+6+(1-n.v)*H)})}
  const S=L.filter(o=>o.n.sel),U=L.filter(o=>!o.n.sel);S.sort((a,b)=>b.n.v-a.n.v);U.sort((a,b)=>b.n.v-a.n.v);
  const SC=lit&&S.length&&S.length<=64?S.map(o=>o.x+o.bw/2):null,lt=o=>{if(!SC)return 0;const cx=o.x+o.bw/2;let b=0;for(const sx of SC){const d=Math.abs(cx-sx),k=d<160?1-d/160:0;if(k>b)b=k}return b*b};
  g.font='9.5px Inter,system-ui,sans-serif';g.textBaseline='middle';const txt=[],halo=a=>'rgba('+s3+','+a+')';
  const one=(o,sl)=>{const n=o.n,top=o.top,bh=bot-top,a=n.m?.35:1,col=m==='heat'?prvHeat(n.v):sl?sel:t.color,li=sl?0:lt(o);g.globalAlpha=a;
    if(sl&&lit){/* lit: a soft halo in the selection light */if(m==='stems'){g.fillStyle=halo(.08);g.beginPath();g.arc(o.x+.75,top,8,0,7);g.fill();g.fillStyle=halo(.16);g.beginPath();g.arc(o.x+.75,top,5.5,0,7);g.fill()}
      else if(m==='lines'){g.fillStyle=halo(.07);g.fillRect(o.x-3,top-5,o.bw+6,10);g.fillStyle=halo(.14);g.fillRect(o.x-1,top-3,o.bw+2,6)}
      else{g.fillStyle=halo(.06);g.fillRect(o.x-4,top-4,o.bw+8,bh+4);g.fillStyle=halo(.11);g.fillRect(o.x-2,top-2,o.bw+4,bh+2)}}
    g.fillStyle=col;
    if(m==='lines'){g.fillRect(o.x,top-1,o.bw,2);g.globalAlpha=a*(.35+.3*li);g.fillRect(o.x,top+1,1,bh-1)}
    else if(m==='stems'){g.globalAlpha=a*(sl?1:.8+.2*li);g.fillRect(o.x,top,1.5,bh);g.beginPath();g.arc(o.x+.75,top,3,0,7);g.fill()}
    else if(m==='heat'){g.globalAlpha=a*.85;g.fillRect(o.x,top,o.bw,bh);if(sl){g.globalAlpha=a;g.strokeStyle=sel;g.lineWidth=1;g.strokeRect(o.x+.5,top+.5,o.bw-1,Math.max(0,bh-1))}}
    else{/* tabs: the look of dsP2Vel */g.globalAlpha=a*(sl?.3:.22+.12*li);g.fillRect(o.x,top,o.bw,bh);g.globalAlpha=a*.8;g.strokeStyle=col;g.lineWidth=1;g.strokeRect(o.x+.5,top+.5,o.bw-1,Math.max(0,bh-1));g.globalAlpha=a;g.fillRect(o.x,top,o.bw,1.5);
      if(o.bw>=30&&bh>=14){const ty=top+8;if(sl||!txt.some(q=>Math.abs(q[0]-o.x)<30&&Math.abs(q[1]-ty)<11)){txt.push([o.x,ty]);g.fillStyle='#ececf1';g.fillText(String(Math.round(n.v*127)),o.x+3,ty)}}}
    if(li>.02&&m!=='stems'){/* lit by a selected velocity nearby: a faint edge of its light on the top */g.globalAlpha=a*.55*li;g.fillStyle=halo(1);g.fillRect(o.x,top-1,o.bw,1)}};
  for(const o of U)one(o,false);for(const o of S)one(o,true);g.globalAlpha=1;g.textBaseline='alphabetic';return true}"""+s[j:]
open(p,'w',encoding='utf-8').write(s);print('ok 3')
# task PRV 4 (Ilja, 13 Dec 06:14): notes really close to a selected note catch a very faint edge of its light. Static, built once
# per piano roll redraw from the selected notes (at most 64), off in Lightest / Live light (orxLite) and with UI.prvLx=false.
s=open(p,encoding='utf-8').read()
rep("prvWaveBehind(g,c,t,w,gh);pqzView(g,c);","prvWaveBehind(g,c,t,w,gh);prvLitPrep(c);pqzView(g,c);")
rep("const H=VELH-12,T=lkT(),sel=T.sel,s3=T.sel3||'245,200,76',bot=h-4,lit=UI.prvLx!==false;","const H=VELH-12,T=lkT(),sel=T.sel,s3=T.sel3||'245,200,76',bot=h-4,lit=UI.prvLx!==false&&!orxLite();")
rep("  if(PRVW.cur&&PRVW.mode==='in')prvWaveIn(g,x,y,nw);","  if(PRVW.cur&&PRVW.mode==='in')prvWaveIn(g,x,y,nw);\n  if(PRVL.r&&!n.sel)prvLitNote(g,x,y,nw);")
rep("function prvWaveSig(t,c){","""const PRVL={r:null};
function prvLitPrep(c){PRVL.r=null;if(UI.prvLx===false||orxLite())return;const R=[];for(const n of c.notes){if(!n.sel||n.m)continue;if(R.length>=64){PRVL.r=null;return}R.push([KEYW+(n.s-PR.x)*PR.ppb,py(n.p),Math.max(3,n.l*PR.ppb-1)])}if(R.length)PRVL.r=R}
function prvLitNote(g,x,y,nw){const D=26;let b=0;for(const[sx,sy,sw] of PRVL.r){const dy=Math.abs(sy-y);if(dy>D+PR.rh)continue;const dx=Math.max(0,sx-(x+nw),x-(sx+sw)),d=Math.hypot(dx,Math.max(0,dy-PR.rh));if(d<D){const k=1-d/D;if(k>b)b=k}}
  if(b<.05)return;g.globalAlpha=.45*b*b;g.fillStyle='rgba('+(lkT().sel3||'245,200,76')+',1)';g.fillRect(x+1,y+1,Math.max(1,nw-2),1);g.globalAlpha=1}
function prvWaveSig(t,c){""")
open(p,'w',encoding='utf-8').write(s);print('ok 4')
