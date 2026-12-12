/*LGF-A*/ /* ===== task LGF round A (Ilja, 12 Dec 2026): Logic ideas he picked. Drag mode menu next to Snap (Overlap, No overlap, X-fade, Shuffle),
   finer snap steps and Snap automation (in the GSN list and menu), Mod+U loops the selected clips, a Skip part (right-click the loop band: it turns red,
   the playhead jumps over it), and the empty space under the tracks (dashed box, double-click adds a track). No timers, no canvases: everything is drawn
   in the arrangement's own redraw and runs on clicks. */
const LGF={pend:null,modes:[['overlap','Overlap','Overlap','Clips can lie on top of each other (as before)'],['noover','No overlap','No overlap','A dropped clip cuts away what is under it: no hidden layers'],['xfade','X-fade','X-fade','Audio clips that overlap get a crossfade over the overlap; MIDI clips cut as in No overlap'],['shuffle','Shuffle','Shuffle','A dropped clip slides against the clip before it, later clips move along: no gaps, no overlaps']],skipArm:false};
function lgfMode(){const m=UI.lgfDrag;return LGF.modes.some(o=>o[0]===m)?m:'overlap'}
function lgfModeName(m){const o=LGF.modes.find(q=>q[0]===m);return o?o[1]:m}
/* after a clip or a block of clips is dropped: apply the drag mode on their tracks (the drag's own undo step covers it) */
function lgfApply(L){const m=lgfMode();if(m==='overlap'||!L||!L.length)return false;const ids=new Set(L.map(c=>c.id)),byT=new Map();let ch=false;
  for(const t of S.tracks)for(const c of t.clips||[])if(ids.has(c.id)){if(!byT.has(t))byT.set(t,[]);byT.get(t).push(c)}
  for(const[t,cs] of byT){cs.sort((p,q)=>p.start-q.start);
    if(m==='shuffle'){for(const c of cs){const oth=t.clips.filter(k=>!ids.has(k.id));let prev=null;for(const k of oth)if(k.start<c.start-1e-6&&(!prev||k.start+k.len>prev.start+prev.len))prev=k;
        if(prev){const e=prev.start+prev.len;if(Math.abs(e-c.start)>1e-6){c.start=+e.toFixed(6);ch=true}}
        let cur=c.start+c.len;for(const k of oth.filter(k=>k.start>=c.start-1e-6).sort((p,q)=>p.start-q.start)){if(k.start<cur-1e-6){k.start=+cur.toFixed(6);ch=true}cur=Math.max(cur,k.start+k.len)}}continue}
    const xf=m==='xfade';
    for(const c of cs){const a=c.start,e=c.start+c.len;let again=true,n=0;
      while(again&&n++<200){again=false;for(const k of t.clips){if(ids.has(k.id))continue;const ks=k.start,ke=k.start+k.len;if(ke<=a+1e-6||ks>=e-1e-6)continue;
        if(xf&&!c.notes&&!k.notes){if(ks<a&&ke<=e+1e-6){const ov=+(ke-a).toFixed(5);k.fo=ov;c.fi=ov;k.foc=.5;c.fic=.5;k.xo=ov;c.xi=ov;ch=true;continue}
          if(ks>a&&ke>=e-1e-6){const ov=+(e-ks).toFixed(5);c.fo=ov;k.fi=ov;c.foc=.5;k.fic=.5;c.xo=ov;k.xi=ov;ch=true;continue}}
        if(ks<a-1e-6){if(splitClip(t,k,a)){again=true;ch=true;break}if(a-ks>ke-a){k.len=+(a-ks).toFixed(6);ch=true;continue}}
        if(ke>e+1e-6){if(splitClip(t,k,e)){again=true;ch=true;break}if(ke-e>e-ks)continue}
        t.clips=t.clips.filter(q=>q!==k);if(selC===k.id)selC=null;SELCS.delete(k.id);ch=true;again=true;break}}}}
  if(ch)dirty=true;return ch}
arr.addEventListener('pointerup',()=>{LGF.pend=null;if(typeof ad==='undefined'||!ad)return;if(ad.k==='move'&&ad.c&&ad.pushed&&!ad.ghost)LGF.pend=[ad.c];else if(ad.k==='block'&&ad.moved&&!ad.rip&&ad.items&&ad.items.length)LGF.pend=ad.items.map(i=>i.c)},true);
arr.addEventListener('pointerup',()=>{const L=LGF.pend;LGF.pend=null;if(!L)return;try{if(lgfApply(L))changed(true)}catch(err){console.warn('drag mode',err)}});
function lgfDragMenu(cx,cy){const cur=lgfMode();openMenu(cx,cy,[{head:'When a dropped clip lands on another'},...LGF.modes.map(o=>({label:o[1],sub:o[3],check:cur===o[0],act:()=>{UI.lgfDrag=o[0]==='overlap'?undefined:o[0];try{saveUI()}catch(e){}lgfDragPaint();toast('Drag: '+o[1]+'.')}}))])}
function lgfDragPaint(){const b=document.getElementById('bDrag');if(!b)return;const m=lgfMode(),l=b.querySelector('b');if(l)l.textContent=lgfModeName(m);b.classList.toggle('on',m!=='overlap');b.setAttribute('aria-label','Drag mode: '+lgfModeName(m))}
function lgfDragMount(){if(document.getElementById('lgfdrg'))return;const sg=document.getElementById('gsngrp');if(!sg)return;const g=document.createElement('div');g.className='cb';g.id='lgfdrg';g.setAttribute('role','group');g.setAttribute('aria-label','Drag mode');
  g.innerHTML='<button id="bDrag" type="button" aria-haspopup="menu" title="Drag mode: what happens when you drop a clip on another one"><svg class="ti" viewBox="0 0 16 16" aria-hidden="true"><rect x="1.5" y="4" width="7" height="8" rx="1.5" fill="none" stroke="currentColor" stroke-width="1.4"/><rect x="7.5" y="4" width="7" height="8" rx="1.5" fill="currentColor" opacity=".55"/></svg><b>Overlap</b><svg class="gsnc" viewBox="0 0 10 10" aria-hidden="true"><path d="M2.5 4l2.5 2.5L7.5 4" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"/></svg></button>';
  sg.after(g);const b=g.firstChild;b.dataset.tip='Drag mode|What happens when you drop a clip on another one: Overlap (as before), No overlap (cuts away what is under it), X-fade (audio crossfades over the overlap), Shuffle (no gaps, later clips move along).|drag';
  b.addEventListener('click',e=>{e.stopPropagation();const r=b.getBoundingClientRect();lgfDragMenu(r.left,r.bottom+4)});lgfDragPaint()}
setTimeout(lgfDragMount,0);setTimeout(lgfDragMount,1600);
{const st=document.createElement('style');st.textContent='#ptabs>#lgfdrg{order:1;margin-right:6px!important}#lgfdrg #bDrag{display:flex!important;align-items:center;gap:4px;width:auto!important;padding:0 6px 0 7px!important;color:#cfe8ff;font:var(--fw6) var(--fs1) var(--ffu)}#lgfdrg #bDrag svg.ti{width:15px;height:15px;color:#aeb4bf}#lgfdrg #bDrag.on svg.ti{color:#f5c84c}#lgfdrg #bDrag b{font-weight:inherit;color:#e8f1ff}#lgfdrg #bDrag .gsnc{width:10px;height:10px;opacity:.7}';document.head.appendChild(st)}
/* Mod+U: the loop takes the selected clips (or the selected range) */
function lgfLoopSel(){let a=Infinity,b=-Infinity;if(SELR&&!rsNarrow(SELR)){a=SELR.b0;b=SELR.b1}else{const ids=new Set([...SELCS,...(selC?[selC]:[])]);for(const t of S.tracks)for(const c of t.clips||[])if(ids.has(c.id)){a=Math.min(a,c.start);b=Math.max(b,c.start+c.len)}}
  if(!(b>a)){toast('Select clips first, then Cmd+U loops them.');return true}pushUndo();if(S.skipR&&S.skipR.a<b&&S.skipR.b>a)S.skipR=null;loopSet({a,b},true);if(LPV)loopCommit();changed(false);dirty=true;return true}
/* Skip part (Logic's skip cycle): S.skipR {a,b}. The playhead jumps from a to b while playing (a stop and start at b: works with every engine) */
function lgfSkipX(){const R=S.skipR;if(!R||!(R.b>R.a))return null;return{a:R.a,b:R.b,x1:X0+(R.a-V.x)*V.ppb,x2:X0+(R.b-V.x)*V.ppb}}
function lgfSkipIcon(g,x,y,c){g.save();g.strokeStyle=c;g.fillStyle=c;g.lineWidth=1.4;g.lineCap='round';g.fillRect(x+5.2,y+5,1.6,6);g.beginPath();g.moveTo(x+1,y+10);g.quadraticCurveTo(x+6,y-1.5,x+11,y+8);g.stroke();g.beginPath();g.moveTo(x+12.6,y+10.6);g.lineTo(x+12.4,y+6.4);g.lineTo(x+8.9,y+8.6);g.closePath();g.fill();g.restore()}
function lgfSkipRuler(g,w){const P=lgfSkipX();if(!P||P.x2<X0||P.x1>w)return;const bh=LGL.bh();g.save();g.beginPath();g.rect(X0,TY+.002,w-X0,RUL);g.clip();g.fillStyle='#c9473f';g.fillRect(P.x1,TY,P.x2-P.x1,bh);
  g.fillStyle='rgba(0,0,0,.18)';g.fillRect(P.x1,TY,3,bh);g.fillRect(P.x2-3,TY,3,bh);const wp=P.x2-P.x1;if(wp>=26){const ix=Math.min(P.x2,w)-19;if(ix>P.x1+4){g.fillStyle='#c9473f';g.fillRect(ix-(wp>=90?34:3),TY,wp>=90?52:22,bh);lgfSkipIcon(g,ix,TY+1,'#fff');if(wp>=90){g.font='600 9px Inter,system-ui,sans-serif';g.fillStyle='#fff';g.fillText('SKIP',ix-29,TY+bh-3.5)}}}g.restore()}/* the mark sits at the right end so the bar numbers stay readable */
function lgfSkipLanes(g,w,h){const P=lgfSkipX();if(!P||P.x2<X0||P.x1>w)return;const ye=Math.min(h,AY+TOTH-V.y);if(ye<=AY)return;g.save();g.beginPath();g.rect(X0,AY,w-X0,ye-AY);g.clip();g.fillStyle='rgba(217,83,79,.11)';g.fillRect(P.x1,AY,P.x2-P.x1,ye-AY);
  g.fillStyle='rgba(225,95,88,.6)';const D=window.devicePixelRatio||1;for(const x of[P.x1,P.x2-1/D])g.fillRect(Math.round(x*D)/D,AY,1/D,ye-AY);g.restore()}
{const _d=drawLoopRuler;drawLoopRuler=function(g,w){const r=_d.apply(this,arguments);try{lgfSkipRuler(g,w)}catch(e){}return r}}
{const _t=tick;tick=function(){const r=_t.apply(this,arguments);try{const R=S.skipR;if(R&&play.on&&!play.counting&&R.b>R.a){const b=curDisp();if(b<R.a-.1)LGF.skipArm=true;else if(LGF.skipArm&&b>=R.a-.02&&b<R.b){LGF.skipArm=false;setTimeout(()=>{if(!play.on||!S.skipR)return;stop();pos=S.skipR.b;start();dirty=true},0)}}}catch(e){}return r}}
{const _s=start;start=function(){const r=_s.apply(this,arguments);try{const R=S.skipR;LGF.skipArm=!!(R&&pos<R.a-.05)}catch(e){}return r}}
function lgfRulerCtx(e){if((typeof RS!=='undefined'&&RS&&!RS.fake)||performance.now()-RSEND<450)return;const{x,y}=arrPt(e);if(x<X0||y<TY-2||y>=TY+RUL)return;
  const K=lgfSkipX();if(K&&x>=K.x1-6&&x<=K.x2+6){e.preventDefault();e.stopImmediatePropagation();openMenu(e.clientX,e.clientY,[{head:'Skip part'},
    {label:'Loop this part instead',sub:'it turns back into the gold loop',act:()=>{pushUndo();const R=S.skipR;S.skipR=null;loopSet({a:R.a,b:R.b},true);if(LPV)loopCommit();changed(false);dirty=true}},
    {label:'Stop skipping it',sub:'the part plays again',act:()=>{pushUndo();S.skipR=null;changed(false);dirty=true;toast('The part plays again.')}}]);return}
  const P=loopX();if(!(P&&S.loopRange&&x>=P.x1-8&&x<=P.x2+8))return;e.preventDefault();e.stopImmediatePropagation();
  openMenu(e.clientX,e.clientY,[{head:'Loop'},{label:S.loop?'Loop off':'Loop on',act:()=>{const b=$('#bLoop');if(b)b.click()}},
    {label:'Skip this part when playing',sub:'it turns red and the playhead jumps over it',act:()=>{pushUndo();const R=S.loopRange;S.skipR={a:R.a,b:R.b};S.loopRange=null;S.loop=false;syncTransportUI();changed(false);dirty=true;toast('Skipping this part: the playhead jumps over the red band.')}},
    {label:'Remove the loop',act:()=>{pushUndo();S.loopRange=null;S.loop=false;syncTransportUI();changed(false);dirty=true;toast('Loop removed. Drag along the ruler to draw a new one.')}}])}
arr.addEventListener('contextmenu',lgfRulerCtx,true);
/* the empty space under the last track: a quiet dashed box; double-click adds a track */
function lgfEmptyBox(w,h){const ye=AY+TOTH-V.y,top=ye+10,bot=Math.min(h-6,ye+MSY0-12);if(bot-top<26||top>h)return null;return{x:X0+10,y:top,w:Math.max(0,Math.min(w,X0+arrW)-X0-20),h:bot-top}}
function lgfEmpty(g,w,h){if(UI.lgfEmpty===false)return;const B=lgfEmptyBox(w,h);if(!B||B.w<120)return;g.save();g.beginPath();g.rect(X0,AY,w-X0,h-AY);g.clip();g.strokeStyle='rgba(255,255,255,.16)';g.lineWidth=1.2;g.setLineDash([5,4]);rr(g,B.x+.5,B.y+.5,B.w-1,B.h-1,7);g.stroke();g.setLineDash([]);
  g.font='500 11px Inter,system-ui,sans-serif';g.fillStyle='rgba(225,228,236,.42)';g.textAlign='center';g.fillText('Double-click: new track   ·   Drop a file: new audio track',B.x+B.w/2,B.y+B.h/2+4);g.textAlign='left';g.restore()}
arr.addEventListener('dblclick',e=>{const{x,y}=arrPt(e);if(x<X0||y<AY)return;const yy=y-AY+V.y;if(yy<TOTH||yy>=TOTH+MSY0)return;e.preventDefault();e.stopImmediatePropagation();
  openMenu(e.clientX,e.clientY,[{head:'New track'},{label:'Instrument track',act:()=>{const a=SCM.get('newmidi');if(a)a.run()}},{label:'Audio track',act:()=>{const a=SCM.get('newaudio');if(a)a.run()}}])},true);
{const _g=lglGrid;lglGrid=function(g,o,w,h){const r=_g.apply(this,arguments);try{lgfSkipLanes(g,w,h);lgfEmpty(g,w,h)}catch(e){}return r}}
try{SCA.push({id:'loop.sel',g:'transport',l:'Loop the selected clips',d:'Mod+U',ic:'M4 9V7a2 2 0 0 1 2-2h8l-2-2M16 11v2a2 2 0 0 1-2 2H6l2 2',run:lgfLoopSel});SCM.set('loop.sel',SCA[SCA.length-1])}catch(e){}
/*LGF-A-END*/
