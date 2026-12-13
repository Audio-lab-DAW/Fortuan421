/* ===== task CHL (13 Dec 2026, Ilja): clean clip corners and a glow selection =====
   Handles (Logic style, pick H1): no corner notches are drawn any more. The clip's side edges are split: the upper half makes the
   clip longer by repeating it (zones 'loopn' / 'loopl', loop cursor), the lower half resizes it ('res' / 'resl'). The fade handle
   is one round dot on the line under the name strip, set 11 px in from the edge so it never sits on an edge zone.
   Selection (pick S1, like Logic): no frame over the corners; the name strip turns light with dark text and the body lifts only a
   little. Hovering a clip shows a thin hint on both side edges (dotted + loop arrow = repeat, plain + bracket = resize). Both are
   drawn into the clip tile cache (its key has the sel and hover flags), so they cost nothing per frame. UI.chl=false brings the old look back. */
const CHL={inset:11,r:7,dot:4,hdr:.6,body:.055,hint:.42};
const chlOn=()=>UI.chl!==false;
/* the fade dot's centre for one side (dir 1 = fade in, -1 = fade out); fpx = fade length in px */
function chlDot(G,fpx,dir){const cy=G.by+(G.top?0:5);return dir>0?{x:G.x+Math.max(fpx,CHL.inset),y:cy}:{x:G.x+G.w-Math.max(fpx,CHL.inset),y:cy}}
/* hit test of a fade handle; fx = the fade's x on the clip (old rule when off) */
function chlFz(x,y,G,fx,dir){if(!chlOn())return Math.abs(x-fx)<7&&Math.abs(y-G.by-4)<7;if(G.w<2*CHL.inset+10)return false;const fpx=dir>0?fx-G.x:G.x+G.w-fx,p=chlDot(G,fpx,dir);return Math.hypot(x-p.x,y-p.y)<CHL.r}
/* drawn on a hovered clip instead of the two white triangles */
function chlFadeH(g,G,fi,fo,tri){if(!chlOn()){tri(G.x+fi,1);tri(G.x+G.w-fo,-1);return}if(G.w<2*CHL.inset+10)return;
  g.save();g.lineWidth=1;for(const[f,d]of[[fi,1],[fo,-1]]){const p=chlDot(G,f,d);g.beginPath();g.arc(p.x,p.y,CHL.dot,0,7);g.fillStyle='#fff';g.fill();g.strokeStyle='rgba(0,0,0,.55)';g.stroke()}g.restore()}
/* a fade drag keeps the distance between the pointer and the fade's real end, so grabbing the dot never makes the fade jump */
function chlOff(ad,dir){if(!chlOn())return 0;if(ad._chlO==null){const G=ad.G,c=ad.c,fx=dir>0?G.x+(c.fi||0)*V.ppb:G.x+G.w-(c.fo||0)*V.ppb;ad._chlO=dir>0?ad.x0-fx:fx-ad.x0}return ad._chlO}
/* the selection look (pick S1, Logic): the name strip turns light with dark text, the body lifts only a little; no frame */
function chlName(g,c,G,ink,mu,lx){if(!c.name)return;const label=(mu?'muted · ':'')+c.name,fs=lfTopFont(G.top),by=G.y+G.top/2+fs*.36+.5;
  g.font='600 '+fs.toFixed(1)+'px Inter,system-ui,sans-serif';g.fillStyle=ink;g.fillText(label,lx,by);const tw=g.measureText(label).width,vw=G.x+G.w-lx;
  const meta=c.notes?`${c.notes.length} notes · ${Math.round(c.len/4)} bars`:`${Math.round(c.len/4*10)/10} bars`;g.font='500 '+Math.max(7,fs*.82).toFixed(1)+'px Inter,system-ui,sans-serif';
  const mw=g.measureText(meta).width;if(vw>tw+mw+30&&!c._crp){g.globalAlpha=.62;g.fillText(meta,G.x+G.w-mw-7,by-.5);g.globalAlpha=1}}
function chlSel(g,c,G,col,CR,mu){let hb,ink;try{hb=shade(col,CHL.hdr);ink=shade(col,-.74)}catch(e){hb='#e9e9ea';ink='#1a1a1c'}
  g.save();rr(g,G.x+.5,G.y,G.w-1,G.h,CR);g.clip();
  g.fillStyle='rgba(255,255,255,'+(G.top?CHL.body:CHL.body*2.2)+')';g.fillRect(G.x,G.y+G.top,G.w,G.h-G.top);
  if(G.top){g.globalAlpha=mu?.6:1;g.fillStyle=hb;g.fillRect(G.x,G.y,G.w,G.top);g.globalAlpha=1;chlName(g,c,G,ink,mu,Math.max(G.x,X0)+5)}
  g.restore()}
/* hover hint on the two side edges: upper half (repeat) = a dotted line with a small loop arrow, lower half (resize) = a plain line
   with a small bracket. Thin, half-transparent, only on the hovered clip, inside the clip so nothing sits over the corners. */
function chlEdges(g,c,G){if(G.h<24||G.w<40)return;const t0=G.y+G.top+3,mid=G.y+G.h/2,b1=G.y+G.h-3,ic=G.h>=46&&G.w>=90;
  g.save();g.strokeStyle='rgba(255,255,255,'+CHL.hint+')';g.fillStyle=g.strokeStyle;g.lineWidth=1.5;g.lineCap='round';
  for(const[x,d]of[[G.x+2.5,1],[G.x+G.w-2.5,-1]]){
    for(let y=t0;y<mid-3;y+=4){g.beginPath();g.arc(x,y,.85,0,7);g.fill()}
    g.beginPath();g.moveTo(x,mid+3);g.lineTo(x,b1);g.stroke();
    if(ic){const ix=x+d*8,uy=(t0+mid)/2,ly=(mid+b1)/2;g.lineWidth=1.2;g.beginPath();g.arc(ix,uy,3.2,-.4*Math.PI,1.3*Math.PI);g.stroke();
      g.beginPath();g.moveTo(ix+1.6,uy-4.6);g.lineTo(ix+.6,uy-3);g.lineTo(ix+2.4,uy-2);g.stroke();
      g.beginPath();g.moveTo(ix-d*2,ly-3.5);g.lineTo(ix+d*1,ly-3.5);g.lineTo(ix+d*1,ly+3.5);g.lineTo(ix-d*2,ly+3.5);g.stroke();g.lineWidth=1.5}}
  g.restore()}
function chlDeco(g,c,G,col,CR,mu,sel){if(sel){chlSel(g,c,G,col,CR,mu);/* the light strip covered the fade dots' upper half: draw them again on top */if(G.bh>=(c.notes?18:24)){g.save();rr(g,G.x+.5,G.y,G.w-1,G.h,CR);g.clip();chlFadeH(g,G,(c.fi||0)*V.ppb,(c.fo||0)*V.ppb,()=>{});g.restore()}}if(c.id===hovC||(c._crp&&c._crp.ch.hov))chlEdges(g,c,G)}
/* no corner notches */
{const _m=ftS2Mark;ftS2Mark=function(g,c,G){if(chlOn())return;return _m.apply(this,arguments)}}
/* split edges: upper half repeats, lower half resizes (a repeat group's inner seams stay plain moves, its outer edges always repeat) */
{const _h=arrHit;arrHit=function(x,y){const r=_h.apply(this,arguments);if(!chlOn()||!r||!r.c||!r.G)return r;const z=r.zone;
  if(z!=='move'&&z!=='res'&&z!=='resl'&&z!=='loopn'&&z!=='loopl')return r;const G=r.G,c=r.c,e=c.rg?crpIdx(r.t).get(c.id):null,f=e?e.f:0,grp=!!(e&&e.ch.ms.length>1);
  const nr=G.x+G.w-x<8&&G.w>14,nl=x-G.x<7&&G.w>18,up=G.h>=16&&y<G.y+G.h/2;
  if(nr&&!(f&2))r.zone=up||grp?'loopn':'res';else if(nl&&!(f&1))r.zone=up||grp?'loopl':'resl';else if(z==='loopn'||z==='loopl')r.zone='move';
  return r}}
try{const L='url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="22" height="22" viewBox="0 0 22 22"><g fill="none" stroke-linecap="round" stroke-linejoin="round"><path d="M16.5 8.5A6 6 0 1 0 17 13" stroke="#000" stroke-width="4"/><path d="M17.5 4.5v4.5H13" stroke="#000" stroke-width="4"/><path d="M16.5 8.5A6 6 0 1 0 17 13" stroke="#fff" stroke-width="1.8"/><path d="M17.5 4.5v4.5H13" stroke="#fff" stroke-width="1.8"/></g></svg>')+'") 11 11, ';
  CUR.loopn=L+'e-resize';CUR.loopl=L+'w-resize'}catch(e){}
/* ===== end of task CHL ===== */
