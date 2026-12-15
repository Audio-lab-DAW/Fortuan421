/* task WFX stage 17 (Ilja 15 Dec 2026, 23:16): the marker drag tag covered the stretch percentages and "1.4.1 · +100 ms" meant nothing.
   Now it sits at the bottom of the clip (the % labels are at the top) and says it in words: "Bar 1, beat 4 · moved 100 ms later"
   (", 16th 2" when it is between beats; "not moved yet" before it moves). Off: UI.wfxX=false. */
{const _t=wzTag;wzTag=function(g,c,G){if(UI.wfxX===false)return _t.apply(this,arguments);if(!ad||ad.c!==c||ad.k!=='wm'||ad.pt==null)return;const P=c.warp.pts,q=P[ad.pt];if(!q)return;if(ad.wzb0==null)ad.wzb0=q.b;
  const og=c.start-c.off,b=og+q.b,x=X0+(b-V.x)*V.ppb,bp=barPos(b+1e-9),ib=bp.inBar,bt=Math.floor(ib+1e-9)+1,six=Math.floor((ib-Math.floor(ib+1e-9))*4+1e-6)+1,b1=(typeof barPos(0).bar==='number'&&barPos(0).bar===0?1:0);
  const ms=Math.round((q.b-ad.wzb0)*60/(S.bpm||120)*1000),t='Bar '+(bp.bar+b1)+', beat '+bt+(six>1?', 16th '+six:'')+'  ·  '+(ms===0?'not moved yet':'moved '+Math.abs(ms)+' ms '+(ms>0?'later':'earlier'));
  g.save();g.font='600 11px Inter, Arial, sans-serif';const tw=g.measureText(t).width+16,tx=Math.max(G.x+4,Math.min(x+8,G.x+G.w-tw-4)),ty=Math.max(G.by+48,G.y+G.h-30);g.fillStyle='rgba(8,10,18,.88)';rr(g,tx,ty,tw,20,10);g.fill();g.strokeStyle=WZY;g.lineWidth=1;g.stroke();g.fillStyle='#ffe39a';g.fillText(t,tx+8,ty+14);g.restore();wzLineShow(x)}}
