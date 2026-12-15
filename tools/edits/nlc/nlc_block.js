/* ===== task NLC (Ilja, 15 Dec 2026): Extra light's unseen savings in the normal looks; blurred shadows baked =====
   Ilja: "can we implement all those [Extra light lessons in the normal look]? ... are there blurred shadows throughout the whole DAW that we can
   cut? ... Or can we not have the blurred shadows baked in so it doesn't have to re-render it?" Only changes nobody can see; each has a switch:
     Sec   the arrangement's section names: their soft shadow (canvas shadowBlur 3, 4 to 10 blurred texts every frame while playing) is drawn
           once per name into a small picture and then copied; with the section strip hidden they were still drawn into a 0-high clip, now
           skipped (UI.nlcSec=false = old way)
     Eq    the Pro EQ display's output curve glow (shadowBlur 8, every frame while the spectrum moves) is drawn once per curve shape and
           copied until a band changes (UI.nlcEq=false)
     Mx15  the Mixer's shared picture canvas at 1.5x instead of 2x on a Retina screen (0.56 of the pixels; UI.nlcMx15=false)
   UI.nlcX=false switches all of them off. Counters NLC_HOOKS.n(). Names start with nlc / NLC. */
const NLC={sec:new Map(),eq:new Map(),n:{secHidden:0,secHit:0,secMiss:0,eqHit:0,eqMiss:0,mx15:0}};
function nlcOn(k){try{return UI.nlcX!==false&&(!k||UI['nlc'+k]!==false)}catch(e){return false}}
/* the device-pixel spot of a CSS point under g's transform; null when the transform turns or skews (the old way draws then) */
function nlcDev(g,x,y){const t=g.getTransform();if(t.b||t.c||t.a<=0||t.d<=0)return null;return{t,x:t.a*x+t.e,y:t.d*y+t.f}}
/* Sec: one picture per name, font, scale and sub-pixel spot (eighth pixels), copied 1:1 at a whole device pixel */
function nlcSecTxt(g,txt,x,y,sh){if(!nlcOn('Sec'))return false;if(sh<1){NLC.n.secHidden++;return true}/* the strip is hidden (clip of 0 height): nothing to draw */const P=nlcDev(g,x,y);if(!P)return false;const a=P.t.a,M=8,fx=Math.round((P.x-Math.floor(P.x))*8)/8,fy=Math.round((P.y-Math.floor(P.y))*8)/8,font=g.font,fill=g.fillStyle;
  const key=txt+'|'+font+'|'+fill+'|'+a+'|'+P.t.d+'|'+fx+'|'+fy;let c=NLC.sec.get(key);
  if(!c){NLC.n.secMiss++;if(NLC.sec.size>160)NLC.sec.clear();c=document.createElement('canvas');const q=c.getContext('2d');q.font=font;const tw=q.measureText(txt).width;
    c.width=Math.ceil(tw*a)+2*M+2;c.height=Math.ceil(16*P.t.d)+2*M;c._ox=M;c._oy=Math.ceil(12*P.t.d)+M;
    q.setTransform(a,0,0,P.t.d,c._ox+fx,c._oy+fy);q.font=font;q.fillStyle=fill;q.shadowColor='rgba(0,0,0,.8)';q.shadowBlur=3;q.fillText(txt,0,0);NLC.sec.set(key,c)}else NLC.n.secHit++;
  g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(c,Math.floor(P.x)-c._ox,Math.floor(P.y)-c._oy);g.restore();return true}
/* Eq: the glowing output curve of one Pro EQ display, kept while its shape, size and spot stay the same */
function nlcEqGlow(g,f,MT,n,og,dy,w,h){if(!nlcOn('Eq'))return false;const P=nlcDev(g,0,0);if(!P)return false;const M=12,t=P.t;
  let hs=2166136261;const Y=new Float32Array(n);for(let k=0;k<n;k++){const y=dy(clamp(20*Math.log10(MT[k]*og),-30,30));Y[k]=y;hs=Math.imul(hs^Math.round(y*64),16777619)}
  const fx=P.x-Math.floor(P.x),fy=P.y-Math.floor(P.y),key=hs+'|'+n+'|'+w+'|'+h+'|'+t.a+'|'+t.d+'|'+fx.toFixed(3)+'|'+fy.toFixed(3);let e=NLC.eq.get(f);
  if(!e||e.key!==key){NLC.n.eqMiss++;const c=e&&e.c||document.createElement('canvas'),W=Math.ceil(w*t.a)+2*M+1,H=Math.ceil(h*t.d)+2*M+1;if(c.width!==W||c.height!==H){c.width=W;c.height=H}const q=c.getContext('2d');
    q.setTransform(1,0,0,1,0,0);q.clearRect(0,0,W,H);q.setTransform(t.a,0,0,t.d,M+fx,M+fy);q.beginPath();for(let k=0;k<n;k++)k?q.lineTo(k*2,Y[k]):q.moveTo(0,Y[k]);
    q.shadowColor='rgba(255,210,122,.6)';q.shadowBlur=8;q.strokeStyle='#ffd27a';q.lineWidth=2;q.stroke();e={c,key};NLC.eq.set(f,e)}else NLC.n.eqHit++;
  g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(e.c,Math.floor(P.x)-M,Math.floor(P.y)-M);g.restore();return true}
/* Mx15: the Mixer's shared canvas resolution (read by mxcGeo) */
function nlcMxD(){const r=window.devicePixelRatio||1;if(nlcOn('Mx15')&&r>=1.75){NLC.n.mx15++;return 1.5}return r}
window.nlcSecTxt=nlcSecTxt;window.nlcEqGlow=nlcEqGlow;window.nlcMxD=nlcMxD;
window.NLC_HOOKS={on:nlcOn,n:()=>Object.assign({},NLC.n,{sec:NLC.sec.size,eq:NLC.eq.size}),clear:()=>{NLC.sec.clear();NLC.eq.clear()}};
/* ===== end of task NLC ===== */
