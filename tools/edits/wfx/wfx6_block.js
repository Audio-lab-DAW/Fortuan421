/* task WFX stage 6: a marker edit renders only around what changed. The last render of the clip (WRPLAST) keeps the points it was made
   from (W.wfx). The new points are compared from both ends; the window runs from WFX.pad before the last unchanged marker in front of the
   change to WFX.pad after the first unchanged one behind it, only that piece of the source goes to the worker, and the result is spliced
   into a copy of the last render with crossfades over those WFX.pad margins (where old and new are the same audio). Falls back to a full
   render when the start or end changed, the mode/settings/tempo changed, a tempo map is on, or the window is over 60 % of the clip. */
function wfxBase(c){return c.buf+'|'+S.bpm+'|'+(c.warp.mode||'')+'|'+(c.warp.q||'')+wseKey(c)}
function wfxPart(c,pts,o,B,id){const base=wfxBase(c);WFX.pm.set(id,{base,pts});if(UI.wfxPart===false||tmapOn())return null;const W=WRPLAST.get(c.id);if(!W||!W.wfx||W.wfx.base!==base)return null;
  const A=W.wfx.pts,n=pts.length,m=A.length,eq=(p,q)=>Math.abs(p.s-q.s)<1e-9&&Math.abs(p.t-q.t)<1e-9,sr=B.buf.sampleRate,T=pts[n-1].t;
  let i=0;while(i<n&&i<m&&eq(pts[i],A[i]))i++;if(i>=n&&i>=m)return null;let k=0;while(k<n-i&&k<m-i&&eq(pts[n-1-k],A[m-1-k]))k++;
  if(i<1||k<1||Math.round(T*sr)!==W.buf.length||W.buf.sampleRate!==sr)return null;
  const ta=pts[i-1].t,tb=pts[n-k].t,pad=c.warp.mode==='cx'?1.2:.5,t0=Math.max(0,ta-pad),t1=Math.min(T,tb+pad);if(t1-t0>.6*T||t1-t0<.01)return null;
  if(c.warp.mode==='beats'&&!(o&&o.ons))return null;
  const sAt=t=>{let j=1;while(j<n-1&&pts[j].t<t)j++;const a=pts[j-1],z=pts[j];return a.s+(z.s-a.s)*(t-a.t)/Math.max(1e-12,z.t-a.t)};
  const s0=sAt(t0),s1=sAt(t1),i0=Math.max(0,Math.floor(s0*sr)),i1=Math.min(B.buf.length,Math.ceil(s1*sr)+Math.round(sr*.05)),S0=i0/sr;if(i1-i0<64)return null;
  const sp=[{s:s0-S0,t:0}];for(const q of pts)if(q.t>t0+1e-9&&q.t<t1-1e-9)sp.push({s:q.s-S0,t:q.t-t0});sp.push({s:s1-S0,t:t1-t0});
  const chs=[];for(let ch=0;ch<B.buf.numberOfChannels;ch++)chs.push(B.buf.getChannelData(ch).slice(i0,i1));
  let o2=o;if(o&&o.ons){o2=Object.assign({},o,{ons:o.ons.filter(x=>x>=S0&&x<=i1/sr).map(x=>x-S0)})}
  const x=Math.round(sr*.2);WFX.pm.set(id,{base,pts,W,off:Math.round(t0*sr),a0:t0>0?Math.max(0,Math.round((ta-t0)*sr)-x):0,xa:t0>0?x:0,b0:t1<T?Math.round((tb-t0)*sr):1e15,xb:t1<T?x:0});return{chs,pts:sp,o:o2}}
function wfxSplice(pm,out,sr){const old=pm.W.buf,C=old.numberOfChannels,ab=ctx.createBuffer(C,old.length,sr),L=out[0].length,off=pm.off,a0=pm.a0,xa=pm.xa,b0=pm.b0,xb=pm.xb;
  for(let ch=0;ch<C;ch++){ab.copyToChannel(old.getChannelData(ch),ch);const dst=ab.getChannelData(ch),src=out[Math.min(ch,out.length-1)];
    for(let j=0;j<L;j++){const di=off+j;if(di<0)continue;if(di>=dst.length)break;let w=1;if(xa&&j<a0+xa)w=j<a0?0:(j-a0)/xa;else if(xb&&j>=b0)w=j>=b0+xb?0:1-(j-b0)/xb;if(w<=0)continue;dst[di]=w>=1?src[j]:dst[di]*(1-w)+src[j]*w}}
  WFX.parts=(WFX.parts||0)+1;return ab}
/* Ilja 15 Dec 20:53: "it didn't fill the screen with the WAV file. Normally it should zoom" and "it's still making the wave taller":
   opening warp fits the clip to the width of the arrangement (sideways zoom, like Ableton's clip view), the track keeps the height it had
   (no auto track zoom while warping) and the wave does not grow taller on hover. Closing goes back to the view from before. */
{const _en=wzEnter;wzEnter=function(c){if(UI.wfxX===false||UI.wzZoom===true||!c||c.notes||!wzOk())return _en.apply(this,arguments);if(WZ.on&&WZ.c===c)return true;
  const was=WZ.on;if(!was){WFX.v0={x:V.x,ppb:V.ppb,y:V.y};const i=wzTrackOf(c);WFX.th=i>=0?lgzTh(i):V.th}
  if(UI.wfxFit!==false&&arrW>100&&c.len>0){const ppb=Math.max(.05,arrW*.92/c.len);V.ppb=ppb;V.x=Math.max(0,c.start-arrW*.04/ppb);if(was&&WZ.sv){WZ.sv.x=V.x;WZ.sv.ppb=V.ppb}}
  return _en.apply(this,arguments)}}
{const _lv=wzLeave;wzLeave=function(){const on=WZ.on,v=WFX.v0;const r=_lv.apply(this,arguments);if(on&&v&&UI.wfxX!==false){V.x=v.x;V.ppb=v.ppb;if(v.y!=null)V.y=v.y;WFX.v0=null;try{clampV();layoutRows();renderHeaders()}catch(e){}UVT.force=1;dirty=true}return r}}
{const _lz=lgzTh;lgzTh=function(x){if(UI.wfxX!==false&&typeof WZ==='object'&&WZ.on&&WZ.t&&UI.wzTall!==true){const t=typeof x==='number'?S.tracks[x]:x;if(t===WZ.t)return Math.max(WFX.th||V.th,72)}return _lz.apply(this,arguments)}}
{const _lq=lgqTarget;lgqTarget=function(c){if(UI.wfxX!==false&&typeof WZ==='object'&&WZ.on&&c===WZ.c)return 1;return _lq.apply(this,arguments)}}
/* Ilja 15 Dec 20:46: "Markers on hits" puts markers only on the hits at the sensitivity you set and deletes every other marker */
{const _a=wzBarAct;wzBarAct=function(id){const c=WZ.c;if(id==='mk'&&c&&UI.wfxX!==false){const L=wzSug(c);if(!L){wrpOns(c);toast('The hits of this clip are still being found. Try again in a moment.');return}
  if(!c.warp||!c.warp.on)warpToggle(c);pushUndo();const P=c.warp.pts,E0=P[0],E1=P[P.length-1],n0=P.length-2;P.length=0;P.push(E0,E1);WZ.sel.clear();WZ.hsel.clear();UNDO.pop();const n=wzAddHits(c,L);if(!n){pushUndo();changed(false)}
  toast(n+' markers on the hits at '+Math.round(wzSens(c)*100)+'% sensitivity'+(n0?', the '+n0+' markers before were removed':'')+'. Undo with ⌘Z.');dirty=true;return}return _a.apply(this,arguments)}}
if(window.WZ_HOOKS)Object.assign(window.WZ_HOOKS,{enter:wzEnter,leave:wzLeave});
