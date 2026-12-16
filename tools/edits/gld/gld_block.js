/* ===== task GLD (Ilja 16 Dec 2026): readable glides in the piano roll. The black line drawn on a note with a slide (FT-F14a) was hard to
   see. Now the slide is drawn the way Bitwig / Live / Melodyne do it, in pitch space and in the note's own colour: a tube that leaves the
   note at the row where the pitch really is, with a dark rim so it reads on every theme, a round tip at the far end (drag it up or down to
   change the range; dragging past the note flips the direction) and the range in semitones beside the tip. Selected notes draw it in the
   selection white, muted ones in grey. Pressure is a soft light swell along the bottom inside the note. Drawn only inside drawPR's own
   redraw (no loop, no timer, no canvas); works in the window and in the clip. UI.gldX=false brings back the old black line. ===== */
const GLD={tips:[],drag:null,MIR:{up:'down',down:'up',scoop:'drop',drop:'scoop',fall:'lift',lift:'fall'}};
function gldOn(){return UI.gldX!==false}
function gldCol(n,col){return n.m?'#8a8e9c':n.sel?(pnfOn()?PNF.sel:lkT().sel):col}
/* the far end of a slide: the end point (start or end of the note) that is farthest from the note's own pitch */
function gldTip(ps){const a=ps[0][1],z=ps[ps.length-1][1];return Math.abs(a)>=Math.abs(z)?{t:Math.max(0,ps[0][0]),st:a}:{t:Math.min(1,ps[ps.length-1][0]),st:z}}
function gldDraw(o,g,w,gh){const T=o.t,ns=o.c.notes,rh=PR.rh,lite=document.body.classList.contains('fxmin');GLD.tips=[];
  g.save();g.beginPath();g.rect(KEYW,PRUL,w-KEYW,gh-PRUL);g.clip();try{gldNotes(g,T,ns,rh,lite,w,gh)}finally{g.restore()}}
function gldNotes(g,T,ns,rh,lite,w,gh){
  for(const n of ns){if(!ftxHas(n))continue;const x=KEYW+(n.s-PR.x)*PR.ppb,y=py(n.p),nw=Math.max(3,n.l*PR.ppb-1);if(x>w||x+nw<KEYW||y>gh+rh*26||y+rh<PRUL-rh*26)continue;
    const col=gldCol(n,T.color),e=n.nex;
    /* pressure: a light swell along the bottom, inside the note */
    if(e.pp&&e.pp.length&&nw>=6&&rh>=6){const bh=Math.max(2,(rh-3)*.55),yb=y+rh-1.5,K=Math.max(2,Math.min(32,Math.round(nw/4)));g.save();rr(g,x,y+1,nw,rh-2,Math.min(3,(rh-2)/2));g.clip();
      g.fillStyle=n.sel?'rgba(8,9,12,.3)':'rgba(255,255,255,.3)';g.beginPath();g.moveTo(x,yb);for(let i=0;i<=K;i++){const t=i/K;g.lineTo(x+t*nw,yb-ftxAt(e.pp,t,1)*bh)}g.lineTo(x+nw,yb);g.closePath();g.fill();g.restore()}
    if(!(e.ps&&e.ps.length))continue;
    const yc=y+rh/2,K=Math.max(8,Math.min(48,Math.round(nw/2))),P=[];for(let i=0;i<=K;i++){const t=i/K;P.push(x+t*nw,yc-ftxAt(e.ps,t,0)*rh)}
    const tw=Math.max(3,Math.min(10,rh*.45));
    /* everything outside the note's own body: the note stays as it is, the tube grows out of its edge */
    g.save();g.beginPath();g.rect(0,0,w,gh+rh*30);g.rect(x+.5,y+1.5,nw-1,rh-3);g.clip('evenodd');g.lineJoin='round';g.lineCap='round';
    /* only the runs that leave the note's row (|st| > 0.35), each joined to the last point inside the row, so no caps poke out of the note's ends */
    const path=()=>{g.beginPath();let on=false;for(let i=0;i<P.length;i+=2){const out=Math.abs(yc-P[i+1])>rh*.35;if(out&&!on){if(i)g.moveTo(P[i-2],P[i-1]),g.lineTo(P[i],P[i+1]);else g.moveTo(P[i],P[i+1]);on=true}else if(on){g.lineTo(P[i],P[i+1]);if(!out)on=false}}};
    path();g.strokeStyle='rgba(0,0,0,.55)';g.lineWidth=tw+2.5;g.stroke();
    g.strokeStyle=col;g.globalAlpha=n.sel?.8:.5;g.lineWidth=tw;g.stroke();g.globalAlpha=1;g.lineWidth=1.5;g.stroke();g.restore();
    const tp=gldTip(e.ps);if(Math.abs(tp.st)<.01)continue;const tx=x+tp.t*nw,ty=yc-tp.st*rh,r=Math.max(2.5,Math.min(5,rh*.32));
    g.beginPath();g.arc(tx,ty,r,0,7);g.fillStyle=col;g.fill();g.strokeStyle='rgba(0,0,0,.65)';g.lineWidth=1.5;g.stroke();
    if(!lite&&rh>=9){const s=(tp.st>0?'+':'−')+Math.round(Math.abs(tp.st)*10)/10;g.font='600 '+Math.min(11,Math.max(9,rh*.6))+'px Inter,system-ui,sans-serif';g.textAlign=tp.t<.5?'right':'left';
      const lx=tp.t<.5?tx-r-3:tx+r+3,ly=ty+3.5;g.lineWidth=3;g.strokeStyle='rgba(0,0,0,.7)';g.strokeText(s,lx,ly);g.fillStyle=col;g.fillText(s,lx,ly);g.textAlign='left'}
    if(e.sk&&GLD.MIR[e.sk]&&tx>=KEYW&&ty>=PRUL&&ty<=gh)GLD.tips.push({x:tx,y:ty,n,r})}}
function gldHit(x,y){for(let i=GLD.tips.length-1;i>=0;i--){const q=GLD.tips[i];if(q.n.nex&&q.n.nex.ps&&Math.hypot(q.x-x,q.y-y)<=Math.max(7,q.r+3))return q}return null}
/* drag the tip: up/down changes the range by whole semitones for this note (or every picked note with the same slide) */
prc.addEventListener('pointerdown',e=>{if(!gldOn()||!PR.open||e.button!==0||PR.tool==='delete'||!GLD.tips.length)return;const{x,y}=prPt(e),q=gldHit(x,y);if(!q)return;
  const o=prClip();if(!o||!o.c.notes.includes(q.n))return;e.stopImmediatePropagation();e.preventDefault();pushUndo();
  const tp=gldTip(q.n.nex.ps),grp=q.n.sel?o.c.notes.filter(m=>m.sel&&m.nex&&m.nex.sk===q.n.nex.sk):[q.n];
  GLD.drag={y0:y,st0:tp.st,grp,k:q.n.nex.sk};try{prc.setPointerCapture(e.pointerId)}catch(_){}prc.style.cursor='ns-resize'},true);
prc.addEventListener('pointermove',e=>{const D=GLD.drag;if(D){e.stopImmediatePropagation();const{y}=prPt(e),st=D.st0+(D.y0-y)/PR.rh,a=Math.max(1,Math.min(24,Math.round(Math.abs(st))));
    const k=(st>0)===(D.st0>0)||Math.abs(st)<.5?D.k:GLD.MIR[D.k];
    for(const n of D.grp){const pts=ftxSlide(k,a);n.nex={...n.nex,ps:pts.map(q=>[ftxR(q[0]),ftxR(q[1])]),sk:k,sa:a}}dirty=true;return}
  if(!gldOn()||pd||!GLD.tips.length)return;const{x,y}=prPt(e);if(gldHit(x,y))prc.style.cursor='ns-resize'},true);
prc.addEventListener('pointerup',e=>{if(!GLD.drag)return;e.stopImmediatePropagation();GLD.drag=null;changed(false);dirty=true;try{if(FTX.open)ftxPaint()}catch(_){}},true);
/* the old look as a switch in the Slide and pressure panel */
{const _b=ftxBuild;ftxBuild=function(){const had=!!FTX.el,el=_b.apply(this,arguments);if(!had&&el){const f=el.querySelector('.ftxf');if(f&&!f.querySelector('[data-a="gld"]')){const b=document.createElement('button');b.dataset.a='gld';
  const lb=()=>{b.textContent=gldOn()?'Old glide look':'New glide look';b.title=gldOn()?'Draw slides as the old thin black line':'Draw slides as coloured tubes with a draggable tip'};lb();
  b.addEventListener('click',ev=>{ev.stopPropagation();UI.gldX=!gldOn();lb();try{saveUI()}catch(_){}dirty=true});f.appendChild(b)}}return el}}
window.GLD_HOOKS={draw:gldDraw,hit:gldHit,tip:gldTip,state:()=>({on:gldOn(),tips:GLD.tips.length,drag:!!GLD.drag})};
/* ===== end task GLD ===== */
