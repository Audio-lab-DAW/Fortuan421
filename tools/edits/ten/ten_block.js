/* ===== task TEN (Ilja, 12 Dec 2026): the theme engine. One place decides how the app looks: the theme, its light or dark half and the
   interface size. It has three parts, none of which runs per frame:
   1. the style pass (task TME, above): fixed dark colours in style rules restated on the theme's ramp, once per change;
   2. the canvas pass (here): in a light theme the pictures drawn on canvases (device displays, mixer pictures, the Map's wave, the meters'
      pictures, the Settings pictures) take the same ramp. A colour is translated the moment it is handed to a canvas, through a table
      (one look-up per colour, filled once), so no drawing code changes and nothing extra is drawn. Dark themes have no translation at all;
   3. the hand-over: after a change of theme or interface size the other engines (light engine, glass, stereoscopes, meter pictures,
      mixer pictures) are told once, in one go, instead of each finding out for itself.
   UI.tenX=false switches the canvas pass and the hand-over off. TEN.info() says what is on. ===== */
const TEN={on:false,gen:1,d:0,v:0,C:new Map(),C2:new Map(),P:[250,250,250],I:[24,25,27],pat:null,t:0,n:0,
 /* pictures on the page that take the ramp (a canvas is asked once, the answer stays on it) ... */
 CV:'#fx,#fxFloat,#mixWin,#mapw,#lfMv,#mPop,#ib,#vizp,.fwin,#set .navAtom,#set #mtrSet,#set .pmfps,#lufsPop,#cpuPop,.pop,.sheet',
 /* ... and the ones that already draw in the theme's own colours */
 CVX:'#main,#pr,.tmcard,.thc,#splash,#about,.wsc,#pushWin,.p1e,#phPrev,#exWave',
 hsl(h,s,l){s/=100;l/=100;const k=n=>(n+h/30)%12,a=s*Math.min(l,1-l),f=n=>Math.round(255*(l-a*Math.max(-1,Math.min(k(n)-3,Math.min(9-k(n),1)))));return[f(0),f(8),f(4)]},
 /* one colour on a dark screen -> the same thing on paper, or null to leave it */
 map(r,g,b,a){const mx=Math.max(r,g,b),mn=Math.min(r,g,b),ch=mx-mn,L=(mx+mn)/510,P=TEN.P,I=TEN.I;if(a===0)return null;
  if(ch<34||(L<.2&&ch<90)){/* a neutral, or a dark tinted ground */
   if(a<1&&mx<40)return[P[0],P[1],P[2],a];/* a darkening veil fades towards the paper instead */
   if(a<1&&mn>200)return[I[0],I[1],I[2],Math.min(1,a*1.25)];/* a white hairline or veil: the ink */
   const t=L<.5?L*.5:.25+(L-.5)*1.5;return[Math.round(P[0]+(I[0]-P[0])*t),Math.round(P[1]+(I[1]-P[1])*t),Math.round(P[2]+(I[2]-P[2])*t),a]}
  if(L>.46){/* a bright colour: the same hue, deep enough to read on paper */const k=.4/L,m=mx*k,s=Math.min(1,(ch/mx)*1.12);return[Math.round(m*(1-s*(1-(r-mn)/ch))),Math.round(m*(1-s*(1-(g-mn)/ch))),Math.round(m*(1-s*(1-(b-mn)/ch))),a]}
  return null},
 col(v){let o=TEN.C.get(v);if(o!==undefined)return o;o=v;let c=null,m;
  if(v.charCodeAt(0)===35){const n=v.length;if(n===4||n===5||n===7||n===9){const h=v.slice(1),x=n<6?[...h].map(q=>q+q).join(''):h;c=[parseInt(x.slice(0,2),16),parseInt(x.slice(2,4),16),parseInt(x.slice(4,6),16),x.length>6?parseInt(x.slice(6,8),16)/255:1]}}
  else if((m=/^rgba?\(\s*([\d.]+)[\s,]+([\d.]+)[\s,]+([\d.]+)(?:\s*[,/]\s*([\d.eE+-]+%?))?\s*\)$/.exec(v)))c=[+m[1],+m[2],+m[3],m[4]==null?1:/%$/.test(m[4])?parseFloat(m[4])/100:+m[4]];
  else if((m=/^hsla?\(\s*([\d.-]+)(?:deg)?[\s,]+([\d.]+)%[\s,]+([\d.]+)%(?:\s*[,/]\s*([\d.eE+-]+%?))?\s*\)$/.exec(v))){c=TEN.hsl(((+m[1]%360)+360)%360,+m[2],+m[3]);c.push(m[4]==null?1:/%$/.test(m[4])?parseFloat(m[4])/100:+m[4])}
  else if(v==='white')c=[255,255,255,1];else if(v==='black')c=[0,0,0,1];
  if(c&&c[0]===c[0]){const q=TEN.map(c[0],c[1],c[2],c[3]);if(q)o=q[3]>=1?'rgb('+q[0]+','+q[1]+','+q[2]+')':'rgba('+q[0]+','+q[1]+','+q[2]+','+(+q[3].toFixed(3))+')'}
  if(TEN.C.size>6000)TEN.C.clear();TEN.C.set(v,o);return o},
 /* the arrangement draws in the theme's own colours already; only its darkening veils (the dark glass under a clip, dimmed areas) are for a dark
    screen. On paper they fade towards the paper instead, so clips keep clean colours */
 ARR:'#arr,#arrBack,#prc',
 veil(v){let o=TEN.C2.get(v);if(o!==undefined)return o;o=v;const m=/^rgba\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*([\d.]+)\s*\)$/.exec(v);
  if(m&&+m[4]<1&&+m[4]>0&&Math.max(+m[1],+m[2],+m[3])<40){const P=TEN.P;o='rgba('+P[0]+','+P[1]+','+P[2]+','+m[4]+')'}if(TEN.C2.size>3000)TEN.C2.clear();TEN.C2.set(v,o);return o},
 /* does this canvas take the ramp? asked once per canvas and theme change; a picture kept in memory follows the drawing it is made in */
 is(cv){let k=cv._ten;if(k!==undefined&&(k>>2)===TEN.gen)return k&3;if(cv.pmOwn)return TEN.is(cv.pmOwn);if(!cv.isConnected)return TEN.d>0?1:TEN.v>0?2:0;
  k=cv.matches(TEN.ARR)?2:cv.closest(TEN.CVX)?0:cv.closest(TEN.CV)?1:0;cv._ten=(TEN.gen<<2)|k;return k},
 patch(){if(TEN.pat)return;const L=[];
  for(const K of[window.CanvasRenderingContext2D,window.OffscreenCanvasRenderingContext2D]){if(!K)continue;const R=K.prototype;
   for(const p of['fillStyle','strokeStyle','shadowColor']){const d=Object.getOwnPropertyDescriptor(R,p);if(!d||!d.set)continue;L.push([R,p,d]);const st=d.set;
    Object.defineProperty(R,p,{configurable:true,enumerable:d.enumerable,get:d.get,set(v){if(typeof v==='string'){const k=TEN.is(this.canvas);if(k)v=k===1?TEN.col(v):TEN.veil(v)}st.call(this,v)}})}
   for(const p of['createLinearGradient','createRadialGradient','createConicGradient']){const d=Object.getOwnPropertyDescriptor(R,p);if(!d||typeof d.value!=='function')continue;L.push([R,p,d]);const f=d.value;
    Object.defineProperty(R,p,{configurable:true,enumerable:d.enumerable,writable:true,value(){const g=f.apply(this,arguments);if(TEN.is(this.canvas)===1)g._ten=1;return g}})}}
  {const R=CanvasGradient.prototype,d=Object.getOwnPropertyDescriptor(R,'addColorStop'),f=d.value;L.push([R,'addColorStop',d]);
   Object.defineProperty(R,'addColorStop',{configurable:true,enumerable:d.enumerable,writable:true,value(o,c){return f.call(this,o,this._ten&&typeof c==='string'?TEN.col(c):c)}})}
  TEN.pat=L},
 unpatch(){if(!TEN.pat)return;for(const[R,p,d]of TEN.pat)Object.defineProperty(R,p,d);TEN.pat=null},
 /* the theme changed (or the app starts): the canvas pass goes on or off at once, the hand-over follows in the same turn */
 sync(){const tok=window.TM_HOOKS&&TM_HOOKS.tokens&&TM_HOOKS.tokens(),on=UI.tenX!==false&&!!tok&&tok.mode==='light'&&document.documentElement.classList.contains('tm-light'),key=on?tok.id+'|'+tok.panel+'|'+tok.ink:'';
  if(key===TEN.key)return;TEN.key=key;TEN.on=on;TEN.gen++;TEN.C.clear();TEN.C2.clear();
  if(on){const h=x=>{const c=TME.hex(x);return[c[0],c[1],c[2]]};TEN.P=h(tok.panel||'#fafafa');TEN.I=h(tok.ink||'#18191b');TEN.patch();
   /* the base tokens every style rule reads take the theme's light values too (the app background, quiet text, the accent, the screens' own tokens) */
   const a=h(tok.accent||'#2A62F0');if(!TEN.el){TEN.el=document.createElement('style');TEN.el.id='tenTok'}
   TEN.el.textContent='html.tm-light{--bg:'+tok.bg+'!important;--mut:'+tok.mut+'!important;--blue:'+tok.accent+'!important;--bl3:'+a.join(',')+'!important;--tm-display:'+tok.panel+'!important;--tm-inkD:'+tok.ink+'!important;--tm-accentD:'+tok.accent+'!important;--tm-selD:'+tok.sel+'!important;--tm-unitD:'+tok.unit+'!important;--tm-overD:'+tok.over+'!important;--ten-paper:'+tok.panel+';--ten-ink:'+tok.ink+';--lsp-flc:'+tok.panel+';--lsp-wlc:'+(tok.strip||tok.panel2)+'}';
   document.head.appendChild(TEN.el);try{TH.wave='dark'}catch(e){}}else{TEN.unpatch();if(TEN.el){TEN.el.remove();TEN.el=null}}
  /* the style pass first (it tells the hand-over itself when it is done), so the engines that read colours from the page read the new ones */
  try{clearTimeout(TME.t);TME.build()}catch(e){console.error('task TEN style pass',e)}TEN.settle()},
 /* the hand-over: every engine that keeps pictures or measures hears about a change once */
 settle(){clearTimeout(TEN.t);TEN.t=setTimeout(()=>{TEN.n++;if(UI.tenX===false)return;
   for(const f of TEN.H)try{f()}catch(e){console.warn('task TEN hand-over',e)}},30)},
 H:[],
 /* scope: a drawing routine whose in-memory pictures belong to the ramp */
 sc(f){return function(){if(!TEN.on)return f.apply(this,arguments);TEN.d++;try{return f.apply(this,arguments)}finally{TEN.d--}}},
 sv(f){return function(){if(!TEN.on)return f.apply(this,arguments);TEN.v++;try{return f.apply(this,arguments)}finally{TEN.v--}}},
 /* the interface size is part of the engine: one call sets it, the same hand-over follows */
 size(p){if(p==null)return UI.scale??100;p=Math.max(75,Math.min(200,Math.round(+p)||100));UI.scale=p;UI.scaleAuto=false;try{applyScale()}catch(e){}try{saveUI()}catch(e){}return p},
 set(o){o=o||{};if(o.size!=null)TEN.size(o.size);if(o.theme){if(o.mode){UI.tmModes=Object.assign({},UI.tmModes,{[o.theme]:o.mode});UI.tmFollow=false}TM_HOOKS.apply(o.theme)}return TEN.info()},
 info(){return{light:TEN.on,canvas:!!TEN.pat,colours:TEN.C.size,theme:window.TM_HOOKS?TM_HOOKS.id():'',mode:window.TM_HOOKS?TM_HOOKS.mode():'',size:UI.scale??100,handovers:TEN.n,style:window.TME?TME.info():null}}};
/* the drawings that keep pictures in memory for the screens of the ramp */
try{drawViz=TEN.sc(drawViz)}catch(e){}try{drawKick=TEN.sc(drawKick)}catch(e){}try{drawPads=TEN.sc(drawPads)}catch(e){}try{drawIV=TEN.sc(drawIV)}catch(e){}
try{drawMixer=TEN.sc(drawMixer)}catch(e){}try{drawMap=TEN.sc(drawMap)}catch(e){}try{drawArr=TEN.sv(drawArr)}catch(e){}try{drawPR=TEN.sv(drawPR)}catch(e){}try{drawGridBig=TEN.sc(drawGridBig)}catch(e){}
/* the Map keeps its picture until the song changes: a change of theme is a new picture too */
try{const _k=mapKey;mapKey=function(){return _k.apply(this,arguments)+'|'+TEN.gen}}catch(e){}
/* the engines the hand-over tells */
TEN.H.push(()=>{try{if(typeof INS==='object')INS._lk=null}catch(e){}},()=>{try{THMX.clear()}catch(e){}},()=>{try{SSE.c.clear()}catch(e){}},
 ()=>{try{if(typeof mxgDirty==='function')mxgDirty()}catch(e){}},()=>{try{window.LSP_HOOKS&&LSP_HOOKS.refresh&&LSP_HOOKS.refresh()}catch(e){}},
 ()=>{try{PHY.cache&&PHY.cache.clear&&PHY.cache.clear()}catch(e){}},()=>{try{const H=document.getElementById('pm2Host');if(H)for(const k of[...H.children])k.remove()}catch(e){}},()=>{dirty=true;try{rfAll()}catch(e){}});
try{TM_HOOKS.applied(()=>TEN.sync())}catch(e){}
{const _s=applyScale;applyScale=function(){const r=_s.apply(this,arguments);try{document.documentElement.style.setProperty('--ten-z',String(ZOOM));TEN.settle()}catch(e){}return r}}
try{document.documentElement.style.setProperty('--ten-z',String(ZOOM))}catch(e){}
TEN.sync();window.TEN=TEN;
/* ===== end task TEN ===== */
