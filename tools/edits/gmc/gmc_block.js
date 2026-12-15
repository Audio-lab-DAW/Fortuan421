/* ===== task GMC (Ilja, 15 Dec 2026: "let's build all of them", the rendering tricks of docs/perf/rendering-tricks-research.md that are
   not baking or light-mode cuts). Part 1: the report header says what the computer really draws with: the WebGL/ANGLE backend (Metal,
   OpenGL, Direct3D), the Skia renderer (Graphite or Ganesh) where the desktop app can tell, the GPU feature status and the start switches.
   Off: UI.gmcRep=false. ===== */
var GMC={gl:'',line:''};
function gmcAngle(r){r=String(r||'');if(/SwiftShader/i.test(r))return'SwiftShader (software, no graphics card)';if(/ANGLE Metal|Metal Renderer/i.test(r))return'ANGLE on Metal';if(/Direct3D11|D3D11/i.test(r))return'ANGLE on Direct3D 11';if(/Direct3D9|D3D9/i.test(r))return'ANGLE on Direct3D 9';if(/Vulkan/i.test(r))return'ANGLE on Vulkan';if(/OpenGL/i.test(r))return/ANGLE/i.test(r)?'ANGLE on OpenGL':'OpenGL';return r?'unknown backend':'no WebGL'}
function gmcGlInfo(){if(GMC.gl)return GMC.gl;try{GMC.gl=String(pr2Gl()).replace(/ · GPU timer queries available$/,'')}catch(e){GMC.gl='?'}return GMC.gl}/* pr2Gl's own short-lived context: no extra canvas */
/* the lines, from the WebGL renderer string (works in every app) and the desktop app's GPU info (fuller from the 15 Dec shell on) */
function gmcLines(gi){const L=[],r=gmcGlInfo(),st=(gi&&gi.status)||{},full=(gi&&gi.full)||null,sw=(gi&&gi.sw)||null;
 L.push('Graphics: '+gmcAngle(r)+' · WebGL renderer '+r);
 let sk='';if(full&&!full.timeout&&!full.error){const k=Object.keys(full).find(k=>/skia.*backend|backend.*skia/i.test(k));if(k)sk=String(full[k])}
 const gk=Object.keys(st).find(k=>/graphite/i.test(k));
 const sw2=sw&&/SkiaGraphite/.test(sw.disableFeatures||'')?'Graphite switched off at start (View > Graphics Renderer: older)':'';
 L.push('Skia renderer: '+(sk?sk+(/graphite/i.test(sk)?' (Graphite)':/ganesh|gl|vulkan/i.test(sk)?' (Ganesh, the older one)':''):gk?'Graphite feature '+st[gk]:'not reported'+(gi?' by this Chromium':' (needs the desktop app)'))+(sw2?' · '+sw2:''));
 if(gi&&Object.keys(st).length)L.push('GPU features: '+Object.keys(st).sort().map(k=>k+' '+st[k]).join(' · '));
 if(sw)L.push('Start switches: ANGLE '+(sw.useAngle||'default')+' · card '+(sw.lowPower?'built-in (low power)':sw.highPerf?'fast (high performance)':'system choice')+(sw.disableFeatures?' · disable-features '+sw.disableFeatures:'')+(sw.enableFeatures?' · enable-features '+sw.enableFeatures:'')+(sw.saved?' · saved '+JSON.stringify(sw.saved):''));
 if(full&&!full.timeout&&!full.error){const ks=Object.keys(full).filter(k=>!/^gpuDevice/.test(k)).slice(0,14);if(ks.length)L.push('GPU details: '+ks.map(k=>k+'='+full[k]).join(' · '))}
 else if(full)L.push('GPU details: '+(full.timeout?'no answer within 4 s':'failed: '+full.error));
 return L}
{const _s=ltpSetup;ltpSetup=async function(){const o=await _s.apply(this,arguments);if(UI.gmcRep===false)return o;try{const D=window.audiolabDesktop;let gi=null;try{if(D&&D.perf&&D.perf.gpuInfo){if(!PR2.gpu)PR2.gpu=await D.perf.gpuInfo();gi=PR2.gpu}}catch(e){}
 const L=gmcLines(gi);GMC.line=L.slice(0,2).join(' · ');const i=o.L.findIndex(l=>/^Screen: /.test(l));o.L.splice(i<0?o.L.length:i+1,0,...L)}catch(e){o.L.push('Graphics: failed '+e)}return o}}
if(typeof bmkHead==='function'){const _h=bmkHead;bmkHead=function(txt){const t=_h.apply(this,arguments);if(UI.gmcRep===false||!GMC.line||t===txt)return t;const a=t.split('\n');a.splice(2,0,GMC.line);return a.join('\n')}}
window.GMC_HOOKS={lines:gmcLines,angle:gmcAngle};
/* Part 2: the Mixer's level meters on ONE WebGL canvas (trick #5). Before: every strip's two bars (.fm u) took a mask-image write and
   every peak mark (.fm s) a gradient write each frame (65 strips = 260 restyled, re-rastered boxes, each its own mask layer). Now the bars'
   values are kept on the elements and one instanced draw paints all of them. The look is the bars' own: each bar design is rendered once
   from its computed CSS (background, design mask, radius, borders, filter, ::before/::after) into a texture, the level cut, the RMS veil
   (INM.VEIL) and the peak line are done exactly as the CSS masks did them. A bar whose look cannot be baked (blend modes, a filter or
   transform on a parent, more than 24 looks) stays a page element, and so do the master's two bars (see gmcGeo). The canvas only spans the
   band of the bars on screen. Headless, bars only (130 bars, Mixer open): raster 5.1 -> 0.9 ms a frame, style 2.1 -> 0.6 ms a frame.
   Off: UI.gmcMx=false (back to the elements at once). */
const GMCM={t:0,f:0,tg:0,ng:0,td:0,on:false,cv:null,gl:null,pr:null,vao:null,buf:null,tex:null,art:new Map(),pend:new Set(),bars:[],geoF:-1,geoDirty:true,dirty:true,ms:null,w:null,sc:1,
  aw:0,ah:0,lost:false,n:0,draws:0,fails:0,band:[0,0],sl:0,sl0:0,clip:0,err:''};
GMCM.off=()=>gmcMxOff();
function gmcMxWant(){return UI.gmcMx!==false&&UI.pr3Mk!==false&&!GMCM.lost&&GMCM.fails<3&&typeof WebGL2RenderingContext==='function'}
/* the bar's look as plain CSS, from a fresh element in the same place (no inline values) */
const GMC_P=['background-color','background-image','background-size','background-position','background-repeat','background-origin','background-clip',
 'mask-image','mask-size','mask-position','mask-repeat','mask-composite','mask-mode','mask-origin','mask-clip','border-top-left-radius','border-top-right-radius','border-bottom-left-radius',
 'border-bottom-right-radius','border-top','border-right','border-bottom','border-left','box-shadow','filter','opacity','box-sizing'];
function gmcCss(cs,pseudo){let t='';for(const k of GMC_P){const v=cs.getPropertyValue(k);if(v&&v!=='none'&&v!=='normal'&&!(k==='opacity'&&v==='1')){t+=k+':'+v+';';if(k==='mask-image')t+='-webkit-mask-image:'+v+';'}}
 if(pseudo)for(const k of['top','left','right','bottom','width','height'])t+=k+':'+cs.getPropertyValue(k)+';';return t}
function gmcLook(u){const t=document.createElement(u.tagName);t.className=u.className;u.parentElement.insertBefore(t,u);const cs=getComputedStyle(t);
 const bad=(cs.mixBlendMode&&cs.mixBlendMode!=='normal')||(cs.transform&&cs.transform!=='none'&&!/^matrix\(1, 0, 0, 1, 0, 0\)$/.test(cs.transform));
 let css=gmcCss(cs),kids='';for(const ps of['::before','::after']){const c2=getComputedStyle(t,ps),ct=c2.content;if(ct&&ct!=='none'&&ct!=='normal'){if(c2.mixBlendMode!=='normal'){t.remove();return null}
  kids+='<div xmlns="http://www.w3.org/1999/xhtml" style="position:absolute;'+gmcCss(c2,1)+'"></div>'}}t.remove();return bad?null:{css,kids}}
/* the parent chain between the bar and the strip list: opacity multiplies, a filter/transform/blend means the bar stays a page element */
function gmcChain(e,ms,memo){if(!e||e===ms)return 1;let v=memo.get(e);if(v!==undefined)return v;const cs=getComputedStyle(e),o=+cs.opacity;
 if((cs.filter&&cs.filter!=='none')||(cs.mixBlendMode&&cs.mixBlendMode!=='normal')||(cs.transform&&cs.transform!=='none'))v=-1;else{const p=gmcChain(e.parentElement,ms,memo);v=p<0?-1:p*(o<1?o:1)}memo.set(e,v);return v}
function gmcGl(M,cls){if(M.gl)return M.gl;const cv=document.createElement('canvas');cv.className=cls;cv.setAttribute('aria-hidden','true');
 const gl=cv.getContext('webgl2',{alpha:true,premultipliedAlpha:true,antialias:false,depth:false,stencil:false,preserveDrawingBuffer:false,powerPreference:'default'});if(!gl){M.fails=9;return null}
 cv.addEventListener('webglcontextlost',e=>{e.preventDefault();M.lost=true;M.off()});
 const sh=(t,src)=>{const s=gl.createShader(t);gl.shaderSource(s,src);gl.compileShader(s);if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw new Error(gl.getShaderInfoLog(s));return s};
 const pr=gl.createProgram();gl.attachShader(pr,sh(gl.VERTEX_SHADER,`#version 300 es
 layout(location=0) in vec4 aR;layout(location=1) in vec4 aV;layout(location=2) in vec4 aU;layout(location=3) in vec4 aC;layout(location=4) in vec2 aX;
 uniform vec2 uS;out vec2 vP;flat out vec4 vR;flat out vec4 vV;flat out vec4 vU;flat out vec4 vC;flat out vec2 vX;
 void main(){vec2 q=vec2(gl_VertexID&1,(gl_VertexID>>1)&1);vec2 p=mix(aR.xy,aR.zw,q);vP=p;vR=aR;vV=aV;vU=aU;vC=aC;vX=aX;gl_Position=vec4(p.x/uS.x*2.-1.,1.-p.y/uS.y*2.,0.,1.);}`));
 gl.attachShader(pr,sh(gl.FRAGMENT_SHADER,`#version 300 es
 precision highp float;uniform sampler2D uT;uniform vec4 uVeil;in vec2 vP;flat in vec4 vR;flat in vec4 vV;flat in vec4 vU;flat in vec4 vC;flat in vec2 vX;out vec4 o;
 void main(){if(vP.x<vX.x||vP.x>=vX.y)discard;
  if(vV.w>.5){o=vC;return;}
  if(vP.y<vV.x)discard;
  vec2 t=(vP-vR.xy)/(vR.zw-vR.xy);vec4 c=texture(uT,mix(vU.xy,vU.zw,t));
  if(vP.y<vV.y)c=vec4(uVeil.rgb*uVeil.a*c.a+c.rgb*(1.-uVeil.a),c.a);
  o=c*vV.z;}`));
 gl.linkProgram(pr);if(!gl.getProgramParameter(pr,gl.LINK_STATUS))throw new Error(gl.getProgramInfoLog(pr));
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);const buf=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,buf);
 for(let i=0;i<5;i++){gl.enableVertexAttribArray(i);gl.vertexAttribPointer(i,i<4?4:2,gl.FLOAT,false,72,i*16);gl.vertexAttribDivisor(i,1)}
 const tex=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,tex);for(const[k,v]of[[gl.TEXTURE_MIN_FILTER,gl.NEAREST],[gl.TEXTURE_MAG_FILTER,gl.NEAREST],[gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE],[gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE]])gl.texParameteri(gl.TEXTURE_2D,k,v);
 gl.useProgram(pr);gl.enable(gl.BLEND);gl.blendFunc(gl.ONE,gl.ONE_MINUS_SRC_ALPHA);gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL,true);
 const vm=/rgba?\(([^)]+)\)/.exec(INM.VEIL),vp=vm?vm[1].split(',').map(Number):[7,8,11,.6];gl.uniform4f(gl.getUniformLocation(pr,'uVeil'),vp[0]/255,vp[1]/255,vp[2]/255,vp[3]==null?1:vp[3]);
 M.uS=gl.getUniformLocation(pr,'uS');M.cv=cv;M.gl=gl;M.pr=pr;M.vao=vao;M.buf=buf;M.tex=tex;M.data=new Float32Array(18*64);return gl}
/* one look -> one picture, rendered by the browser itself from the CSS (an SVG with the element inside), at the bar's size in device px */
function gmcArt(M,key,lk,w,h,W,H){if(M.art.has(key)||M.pend.has(key))return;M.pend.add(key);
 const svg='<svg xmlns="http://www.w3.org/2000/svg" width="'+W+'" height="'+H+'" viewBox="0 0 '+w+' '+h+'" preserveAspectRatio="none"><foreignObject x="0" y="0" width="'+w+'" height="'+h+'"><div xmlns="http://www.w3.org/1999/xhtml" style="position:relative;margin:0;width:'+w+'px;height:'+h+'px;'+(lk.box||'')+lk.css.replace(/"/g,"'")+'">'+lk.kids.replace(/style="([^"]*)"/g,(m,a)=>'style="'+a.replace(/"/g,"'")+'"')+'</div></foreignObject></svg>';
 const im=new Image();im.onload=()=>{M.pend.delete(key);const c=document.createElement('canvas');c.width=W;c.height=H;const x=c.getContext('2d');x.drawImage(im,0,0,W,H);M.art.set(key,{c,W,H,u:null});M.atlas=null;M.dirty=true;M.geoDirty=true};
 im.onerror=()=>{M.pend.delete(key);M.art.set(key,null)};im.src='data:image/svg+xml;charset=utf-8,'+encodeURIComponent(svg)}
/* all looks side by side in one texture */
function gmcAtlas(M){const gl=M.gl;if(M.atlas)return true;let W=0,H=0;for(const a of M.art.values())if(a){W+=a.W+2;H=Math.max(H,a.H)}if(!W)return false;
 const mx=gl.getParameter(gl.MAX_TEXTURE_SIZE);if(W>mx||H>mx)return false;const c=document.createElement('canvas');c.width=W;c.height=H;const x=c.getContext('2d');let px=0;
 for(const a of M.art.values())if(a){x.drawImage(a.c,px,0);a.u=[px/W,0,(px+a.W)/W,a.H/H];px+=a.W+2}
 gl.bindTexture(gl.TEXTURE_2D,M.tex);gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,c);M.atlas=c;return true}
/* where every bar and peak box is, in device px of the canvas; read again when the Mixer changes, is scrolled or every 90 frames */
function gmcGeo(){const M=GMCM,w=M.w,ms=M.ms;M.geoF=FRN;M.geoDirty=false;const R=ms.getBoundingClientRect();if(!(R.width>0)||!ms.offsetWidth){M.bars=[];return}
 const k=R.width/ms.offsetWidth,sc=k*(window.devicePixelRatio||1);M.sc=sc;M.zk=k;const L=[];let y0=1e9,y1=-1e9;const mst=ms.querySelector(':scope>.mx.master');let mL=1e9;
 if(mst){const r=mst.getBoundingClientRect();if(getComputedStyle(mst).position==='sticky')mL=(r.left-R.left)*(window.devicePixelRatio||1)}
 const cw=ms.clientWidth*k,ch=ms.clientHeight*k,memo=new Map(),keys=M.keys||(M.keys=new Map());if(M.keysK!==M.zk0||keys.size>200){keys.clear();M.keysK=M.zk0}
 for(const u of ms.querySelectorAll('.fm>u')){const r=u.getBoundingClientRect();if(!(r.width>0&&r.height>0)||r.right<R.left||r.left>R.left+cw||r.bottom<R.top||r.top>R.top+ch){if(u._gmc)gmcGive(u);continue}
  const isM=!!u.closest('.mx.master');if(isM){if(u._gmc)gmcGive(u);continue}/* the master's two bars stay page elements: they sit lower and taller, and taking them in would double the canvas height (every pixel of it is drawn again when it changes) */const al=gmcChain(u.parentElement,ms,memo);if(al<0){if(u._gmc)gmcGive(u);continue}
  const w0=u.offsetWidth,h0=u.offsetHeight,dp=window.devicePixelRatio||1,RX=Math.round(R.left*dp),RY=Math.round(R.top*dp),x0=Math.round(r.left*dp)-RX,x1=Math.round(r.right*dp)-RX,ya=Math.round(r.top*dp)-RY,yb=Math.round(r.bottom*dp)-RY;
  const lsig=u.className+'|'+(u.parentElement&&u.parentElement.className)+'|'+(u.closest('.mx')||{}).className+'|'+w0+'x'+h0+'|'+(x1-x0)+'x'+(yb-ya);let key=keys.get(lsig);
  if(key===undefined){const lk=gmcLook(u);key=lk?lk.css+lk.kids+'|'+w0+'x'+h0+'|'+(x1-x0)+'x'+(yb-ya):null;keys.set(lsig,key);if(key&&!M.art.has(key)){if(M.art.size+M.pend.size>=24)key=null;else gmcArt(M,key,lk,w0,h0,x1-x0,yb-ya)}}
  if(!key||M.art.get(key)===null){if(u._gmc)gmcGive(u);continue}
  const s=u._s,sr=[x0,x1,yb];
  L.push({u,s,key,x0,x1,ya,yb,al,clip:isM?1e9:mL,sr,h0});if(ya<y0)y0=ya;if(yb>y1)y1=yb}
 M.bars=L;M.band=L.length?[Math.max(0,y0-4),y1+4]:[0,0];M.place=true;M.sl0=ms.scrollLeft;M.sl=ms.scrollLeft;M.dirty=true}
/* a bar goes back to the page: its own values are written again by the next frame */
function gmcGive(u){u._gmc=0;u.classList.remove('gmcH');u._c=null;u._mk=null;u._iv=null;if(u._s){u._s.classList.remove('gmcH');u._s._b=null;u._s._pk=null;u._s._d=null}}
function gmcTake(u){if(u._gmc)return;u._gmc=1;u.classList.add('gmcH');u.style.removeProperty('mask-image');u.style.removeProperty('box-shadow');if(u._s){u._s.classList.add('gmcH')}}
function gmcMxOff(){const M=GMCM;M.on=false;for(const b of M.bars)gmcGive(b.u);M.bars=[];if(M.cv){M.cv.remove()}if(M.w)M.w.classList.remove('gmcOn')}
/* the frame: place the canvas, read the places when needed, take over the bars whose look is ready, one draw */
function gmcMxFrame(){const M=GMCM;const w=document.getElementById('mixWin');if(!w||w.hidden||!MXV||!gmcMxWant()){if(M.on)gmcMxOff();return}
 let ms;try{ms=pm4Mxs(w)}catch(e){ms=w.querySelector('.mxs')}if(!ms||!ms.parentElement)return;
 if(!M.gl){try{if(!gmcGl(M,'gmcMx'))return}catch(e){M.fails++;M.err=String(e);console.warn('GMC meters',e);return}}
 if(M.ms!==ms){M.ms=ms;M.geoDirty=true;if(!ms._gmcS){ms._gmcS=1;ms.addEventListener('scroll',()=>{GMCM.geoDirty=true},{passive:true});try{new ResizeObserver(()=>{GMCM.geoDirty=true}).observe(ms)}catch(e){}}}
 M.w=w;if(!M.on){M.on=true;w.classList.add('gmcOn');M.geoDirty=true}
 if(M.cv.parentElement!==ms.parentElement||M.cv.previousElementSibling!==ms)ms.after(M.cv);
 const tn=performance.now(),zk=(typeof ZOOM==='number'?ZOOM:1)+'|'+w.className+'|'+innerWidth+'x'+innerHeight+'|'+(window.devicePixelRatio||1);if(M.geoDirty||tn-(M.geoT||0)>2000||M.n!==ms.childElementCount||M.zk0!==zk||M.mxv!==MXV){M.n=ms.childElementCount;M.zk0=zk;M.mxv=MXV;M.geoT=tn;gmcGeo();M.tg+=performance.now()-tn;M.ng++}
 if(!gmcAtlas(M))return;const t1=performance.now();gmcMxDraw();M.td+=performance.now()-t1}
function gmcMxDraw(){const M=GMCM,gl=M.gl,ms=M.ms,dp=window.devicePixelRatio||1;const k=M.zk||1,cw=Math.round(ms.clientWidth*k*dp),b0=M.band[0],bh=Math.max(1,Math.round(M.band[1]-b0));
 if(M.place||M.aw!==cw||M.ah!==bh||M.ab!==b0){M.place=false;const cv=M.cv,P=ms.parentElement,PR=P.getBoundingClientRect(),R=ms.getBoundingClientRect(),kp=PR.width/(P.offsetWidth||1)||1;if(M.aw!==cw||M.ah!==bh){cv.width=cw;cv.height=bh}M.aw=cw;M.ah=bh;M.ab=b0;
  const RX=Math.round(R.left*dp)/dp,RY=Math.round(R.top*dp)/dp,css='position:absolute;pointer-events:none;left:'+((RX-PR.left)/kp-P.clientLeft)+'px;top:'+((RY-PR.top)/kp-P.clientTop+b0/dp/kp)+'px;width:'+(cw/dp/kp)+'px;height:'+(bh/dp/kp)+'px;z-index:0';if(M.css!==css){M.css=css;cv.style.cssText=css}M.dirty=true}
 const sh=-(ms.scrollLeft-M.sl0)*k*dp;let n=0,d=M.data;const need=M.bars.length*2*18;if(d.length<need)d=M.data=new Float32Array(need*2);let chg=M.dirty||sh!==M.sh;M.sh=sh;
 const put=(x0,y0,x1,y1,c0,c1,c2,c3,u0,u1,u2,u3,r,g,b,a,k0,k1)=>{let i=n*18;d[i++]=x0;d[i++]=y0;d[i++]=x1;d[i++]=y1;d[i++]=c0;d[i++]=c1;d[i++]=c2;d[i++]=c3;d[i++]=u0;d[i++]=u1;d[i++]=u2;d[i++]=u3;d[i++]=r;d[i++]=g;d[i++]=b;d[i++]=a;d[i++]=k0;d[i]=k1;n++};const pk=M.pk||(M.pk=[]);pk.length=0;
 for(const B of M.bars){const u=B.u,a=M.art.get(B.key);if(!a||!a.u)continue;if(!u._gmc)gmcTake(u);
  const H=B.yb-B.ya,c=u._gc,v=c==null?0:(100-c)/100,cut=B.yb-v*H-b0,vy=(u._gv||0)*M.sc;const x0=B.x0+sh,x1=B.x1+sh,cl=B.clip;
  if(u._gk!==c||u._gk2!==u._gv){u._gk=c;u._gk2=u._gv;chg=true}
  if(v>0)put(x0,B.ya-b0,x1,B.yb-b0,cut,B.ya-b0+vy,B.al,0,a.u[0],a.u[1],a.u[2],a.u[3],0,0,0,0,0,cl);
  const s=B.s;if(s&&B.sr&&s._gb){const H2=B.h0,S=dp*(typeof ZOOM==='number'?ZOOM:1),y0=parseFloat(s._gb)/100*H2,ya=Math.round(y0*S),yb=Math.max(ya+1,Math.round((y0+(s._gh||1.5))*S)),f=M.sc/S;const by=B.sr[2]-b0,col=s._gc2||[1,1,1,1];
   if(s._gk!==s._gb){s._gk=s._gb;chg=true}pk.push(B.sr[0]+sh,by-yb*f,B.sr[1]+sh,by-ya*f,col,cl)}}
 for(let j=0;j<pk.length;j+=6){const c=pk[j+4];put(pk[j],pk[j+1],pk[j+2],pk[j+3],0,0,1,1,0,0,0,0,c[0]*c[3],c[1]*c[3],c[2]*c[3],c[3],0,pk[j+5])}
 if(!chg)return;M.dirty=false;M.draws++;gl.viewport(0,0,M.aw,M.ah);gl.clearColor(0,0,0,0);gl.clear(gl.COLOR_BUFFER_BIT);if(!n)return;gl.useProgram(M.pr);gl.bindVertexArray(M.vao);gl.bindBuffer(gl.ARRAY_BUFFER,M.buf);
 gl.bufferData(gl.ARRAY_BUFFER,d.subarray(0,n*18),gl.DYNAMIC_DRAW);gl.uniform2f(M.uS,M.aw,M.ah);gl.bindTexture(gl.TEXTURE_2D,M.tex);gl.drawArraysInstanced(gl.TRIANGLE_STRIP,0,4,n)}
function gmcRgba(c){const m=/rgba?\(([^)]+)\)/.exec(String(c||''));if(!m)return[1,1,1,1];const p=m[1].split(/[ ,/]+/).filter(Boolean).map(Number);return[p[0]/255,p[1]/255,p[2]/255,p[3]==null?1:p[3]]}
/* the values: always kept on the elements; written as styles only while the bar is still a page element */
{const _b=pr3Bar;pr3Bar=function(u,c){u._gc=+c;if(u._gmc){if(!u._B){_b.apply(this,arguments);u.style.removeProperty('mask-image')}return}return _b.apply(this,arguments)}}
{const _p=pr3Pk;pr3Pk=function(s,b2,u){s._gb=b2;const B=u&&u._B;if(B&&s._gs!==B.scol){s._gs=B.scol;s._gc2=gmcRgba(B.scol)}if(B)s._gh=B.sh;if(u&&u._gmc)return;return _p.apply(this,arguments)}}
{const _v=INM.veil;INM.veil=function(el,y){if(!el||!el._gmc){const r=_v.apply(this,arguments);if(el)el._gv=el._iv||0;return r}
 const q=y>0?Math.round(y*2)/2:0,o=el._gv;if(q===o)return;if(o!=null&&q&&o&&Math.abs(q-o)<1.5&&FRN-(el._ivf||0)<3)return;el._gv=q;el._ivf=FRN}}
{const _f=frame0;frame0=function(now){const f0=FRN,r=_f.apply(this,arguments);if(FRN!==f0&&(GMCM.on||pr3MixOn()))try{const t0=performance.now();gmcMxFrame();GMCM.t+=performance.now()-t0;GMCM.f++}catch(e){GMCM.fails++;GMCM.err=String(e);console.warn('GMC meters',e);try{gmcMxOff()}catch(e2){}}return r};try{Object.defineProperty(frame0,'name',{value:'frame0'})}catch(e){}}
/* a Mixer fit, grow or rebuild moves the bars: read their places again */
{const _g=mxFit;mxFit=function(){const r=_g.apply(this,arguments);GMCM.geoDirty=true;return r}}{const _g=mxsFit;mxsFit=function(){const r=_g.apply(this,arguments);GMCM.geoDirty=true;return r}}{const _g=msqGrow;msqGrow=function(){const r=_g.apply(this,arguments);GMCM.geoDirty=true;return r}}{const _g=renderMixer;renderMixer=function(){const r=_g.apply(this,arguments);GMCM.geoDirty=true;return r}}
{const st=document.createElement('style');st.id='gmcCss';st.textContent='.gmcH{visibility:hidden!important}';document.head.appendChild(st)}
window.GMC_HOOKS.mx=()=>({ms:+(GMCM.t/Math.max(1,GMCM.f)).toFixed(3),f:GMCM.f,tg:+GMCM.tg.toFixed(1),ng:GMCM.ng,td:+GMCM.td.toFixed(1),on:GMCM.on,bars:GMCM.bars.length,looks:GMCM.art.size,draws:GMCM.draws,fails:GMCM.fails,err:GMCM.err,taken:GMCM.bars.filter(b=>b.u._gmc).length});
/* ---- task GMC 3: the track header level meters (.hdr .vm bars and peak lines) on one more WebGL canvas, a narrow column over the meters
   inside #hdrclip. Same values (pr3Hb level, pr3HPk peak line, INM.veil RMS veil), same look (the bar's CSS plus its box's ::after stripes,
   baked once per look), same device-pixel steps. Scrolling moves the drawing by the header list's own whole-device-pixel offset.
   The bars stay page elements while the list is pinched, in the per-level colour designs and in the old height mode (UI.pr3Hm=false).
   Off: UI.gmcHd=false (back to the elements at once). */
const GMCH={t:0,f:0,tg:0,ng:0,td:0,on:false,cv:null,gl:null,art:new Map(),pend:new Set(),bars:[],geoDirty:true,dirty:true,sc:1,aw:0,ah:0,lost:false,draws:0,fails:0,err:'',hc:null,hi:null,ty0:0,sh:0,cx:0,tyS:0,tyF:0};
GMCH.off=()=>gmcHdOff();
const GMCO={hb:pr3Hb,hpk:pr3HPk};
function gmcHTy(H){const m=/translate3d\([^,]*,\s*(-?[\d.]+)px/.exec(H.style.transform||'');return(parseFloat(H.style.top)||0)+(m?+m[1]:0)}
function gmcHdWant(){return UI.gmcHd!==false&&UI.pr3Hm!==false&&!GMCH.lost&&GMCH.fails<3&&typeof WebGL2RenderingContext==='function'&&!(typeof hfdCss==='function'&&hfdCss.dyn)}
function gmcHdGive(b){b._gmc=0;b.classList.remove('gmcH');b._iv=null;b._gk=undefined;const u=b._u;if(u){u.classList.remove('gmcH');u._gk=undefined;u._gmH=0}
 try{if(b._gh!=null)GMCO.hb(b,b._gh);if(u&&u._gp!=null)GMCO.hpk(u,u._gp,b);if(b._gv)INM.veil(b,b._gv)}catch(e){}}
function gmcHdTake(b){if(b._gmc)return;b._gmc=1;b.classList.add('gmcH');if(b._u){b._u._gmH=1;b._u.classList.add('gmcH')}}
function gmcHdOff(){const M=GMCH;M.on=false;for(const B of M.bars)if(B.b._gmc)gmcHdGive(B.b);M.bars=[];if(M.cv)M.cv.remove()}
/* the look of one header bar: the bar's own CSS, the stripes its box lays over it (::after), the box's rounding */
function gmcHdLook(b,i){const t=document.createElement(b.tagName);t.className=b.className;i.insertBefore(t,b);const cs=getComputedStyle(t);
 if((cs.mixBlendMode&&cs.mixBlendMode!=='normal')||(cs.transform&&cs.transform!=='none')){t.remove();return null}
 const X=(ps,c2)=>'<div xmlns="http://www.w3.org/1999/xhtml" style="position:absolute;'+gmcCss(c2,1)+'"></div>';let bk='',ak='';
 for(const ps of['::before','::after']){const c2=getComputedStyle(t,ps),ct=c2.content;if(ct&&ct!=='none'&&ct!=='normal'){if(c2.mixBlendMode!=='normal'){t.remove();return null}bk+=X(ps,c2)}}
 /* the bar's own place across its box (some designs draw it as a thin centred line), full height: the level is cut in the drawing */
 const geo='left:'+cs.left+';width:'+cs.width+';margin-left:'+cs.marginLeft+';bottom:0;height:100%;';const css=gmcCss(cs);t.remove();
 const c2=getComputedStyle(i,'::after'),ct=c2.content;if(ct&&ct!=='none'&&ct!=='normal'){if(c2.mixBlendMode&&c2.mixBlendMode!=='normal')return null;ak=X('::after',c2)}
 const ci=getComputedStyle(i);let box='overflow:hidden;';for(const k of['border-top-left-radius','border-top-right-radius','border-bottom-left-radius','border-bottom-right-radius'])box+=k+':'+ci.getPropertyValue(k)+';';
 return{box,css:'',kids:'<div xmlns="http://www.w3.org/1999/xhtml" style="position:absolute;'+geo+css+'">'+bk+'</div>'+ak}}
/* where the bars are, in device px of #hdrclip at the list's current offset; the rows of one screen above and below are taken in too */
function gmcHdGeo(){const M=GMCH,hc=M.hc,hi=M.hi;M.geoDirty=false;M.geoT=performance.now();const dp=window.devicePixelRatio||1,CR=hc.getBoundingClientRect();
 if(!(CR.width>0)||!hc.offsetWidth){for(const B of M.bars)if(B.b._gmc)gmcHdGive(B.b);M.bars=[];return}
 const k=CR.width/hc.offsetWidth;M.sc=k*dp;M.zk=k;const RX=Math.round(CR.left*dp),RY=Math.round(CR.top*dp),ch=hc.clientHeight*k,memo=new Map(),keys=M.keys||(M.keys=new Map());
 if(keys.size>200)keys.clear();const L=[],seen=new Set();let xa=1e9,xb=-1e9;
 for(const b of hi.querySelectorAll('.hdr .vm>i>b')){const i=b.parentElement,r=i.getBoundingClientRect();
  if(!(r.width>0&&r.height>0)||r.bottom<CR.top-ch||r.top>CR.bottom+ch||r.right<CR.left||r.left>CR.right){if(b._gmc)gmcHdGive(b);continue}
  const al=gmcChain(i,hi,memo);if(al<=0){if(b._gmc)gmcHdGive(b);continue}
  /* the bar fills its box inside the border; the box can be a fraction of a px wide (offsetWidth would round it) */const bl=r.left+i.clientLeft*k,bt=r.top+i.clientTop*k,br=r.right-(i.offsetWidth-i.clientWidth-i.clientLeft)*k,bb=r.bottom-(i.offsetHeight-i.clientHeight-i.clientTop)*k,w0=(br-bl)/k,h0=(bb-bt)/k;
  const x0=Math.round(bl*dp)-RX,x1=Math.round(br*dp)-RX,ya=Math.round(bt*dp)-RY,yb=Math.round(bb*dp)-RY;if(x1<=x0||yb<=ya){if(b._gmc)gmcHdGive(b);continue}
  const hd=i.closest('.hdr'),lsig=b.className+'|'+i.className+'|'+(hd?hd.className:'')+'|'+w0.toFixed(2)+'x'+h0.toFixed(2)+'|'+(x1-x0)+'x'+(yb-ya);let key=keys.get(lsig);
  if(key===undefined){const lk=gmcHdLook(b,i);key=lk?lk.box+lk.css+lk.kids+'|'+w0.toFixed(2)+'x'+h0.toFixed(2)+'|'+(x1-x0)+'x'+(yb-ya):null;keys.set(lsig,key);if(key&&!M.art.has(key)){if(M.art.size+M.pend.size>=24)key=null;else gmcArt(M,key,lk,w0,h0,x1-x0,yb-ya)}}
  if(!key||M.art.get(key)===null){if(b._gmc)gmcHdGive(b);continue}
  seen.add(b);L.push({b,key,x0,x1,ya,yb,al,h0});if(x0<xa)xa=x0;if(x1>xb)xb=x1}
 for(const B of M.bars)if(B.b._gmc&&!seen.has(B.b))gmcHdGive(B.b);
 M.cx=L.length?xa:0;M.cw=L.length?xb-xa:0;M.chd=Math.round(ch*dp);M.rx=RX;M.ry=RY;M.bars=L;M.ty0=gmcHTy(hi);M.sh=0;M.place=true;M.dirty=true}
function gmcHdFrame(){const M=GMCH,hc=document.getElementById('hdrclip'),hi=document.getElementById('hdrin');
 if(!hc||!hi||!gmcHdWant()||hi.classList.contains('uvz')||!hc.offsetWidth){if(M.on)gmcHdOff();return}
 if(!M.gl){try{if(!gmcGl(M,'gmcHd'))return}catch(e){M.fails++;M.err=String(e);console.warn('GMC header meters',e);return}}
 if(M.hi!==hi||M.hc!==hc){M.hi=hi;M.hc=hc;M.geoDirty=true;if(!hi._gmcS){hi._gmcS=1;try{const ro=new ResizeObserver(()=>{GMCH.geoDirty=true});ro.observe(hi);ro.observe(hc)}catch(e){}}}
 if(!M.on){M.on=true;M.geoDirty=true}if(M.cv.parentElement!==hc){hc.appendChild(M.cv);M.place=true}
 /* a scroll moves the list by whole device px: the drawing follows; when it stops, the places are read again (new rows come into the band) */
 const ty=gmcHTy(hi),tn=performance.now();if(ty!==M.tyS){M.tyS=ty;M.tyF=FRN}else if(M.tyF&&FRN-M.tyF>6){M.tyF=0;M.geoDirty=true}
 const zk=(typeof ZOOM==='number'?ZOOM:1)+'|'+innerWidth+'x'+innerHeight+'|'+(window.devicePixelRatio||1)+'|'+hi.childElementCount+'|'+hi.className+'|'+(hfdCss.k||'');
 if(M.geoDirty||tn-(M.geoT||0)>1000||M.zk0!==zk){if(M.zk0!==zk&&M.keys)M.keys.clear();M.zk0=zk;gmcHdGeo();M.tg+=performance.now()-tn;M.ng++}
 if(!M.bars.length){if(M.cv.width){M.cv.width=0;M.aw=0}return}
 if(!gmcAtlas(M))return;const t1=performance.now();gmcHdDraw();M.td+=performance.now()-t1}
const GMC_RED=[1,59/255,59/255,1],GMC_WH=[1,1,1,1];
function gmcHdDraw(){const M=GMCH,gl=M.gl,hc=M.hc,dp=window.devicePixelRatio||1,cw=Math.max(1,M.cw),chd=Math.max(1,M.chd);
 if(M.place||M.aw!==cw||M.ah!==chd){M.place=false;const cv=M.cv,k=M.zk||1,CR=hc.getBoundingClientRect();if(M.aw!==cw||M.ah!==chd){cv.width=cw;cv.height=chd}M.aw=cw;M.ah=chd;
  const css='position:absolute;pointer-events:none;left:'+((M.rx/dp-CR.left)/k-hc.clientLeft+M.cx/dp/k)+'px;top:'+((M.ry/dp-CR.top)/k-hc.clientTop)+'px;width:'+(cw/dp/k)+'px;height:'+(chd/dp/k)+'px';if(M.css!==css){M.css=css;cv.style.cssText=css}M.dirty=true}
 const sh=Math.round((gmcHTy(M.hi)-M.ty0)*M.sc);let chg=M.dirty||sh!==M.sh;M.sh=sh;let n=0,d=M.data;const need=M.bars.length*2*18;if(d.length<need)d=M.data=new Float32Array(need*2);
 const put=(x0,y0,x1,y1,c0,c1,c2,c3,u0,u1,u2,u3,r,g,b,a)=>{let i=n*18;d[i++]=x0;d[i++]=y0;d[i++]=x1;d[i++]=y1;d[i++]=c0;d[i++]=c1;d[i++]=c2;d[i++]=c3;d[i++]=u0;d[i++]=u1;d[i++]=u2;d[i++]=u3;d[i++]=r;d[i++]=g;d[i++]=b;d[i++]=a;d[i++]=-1e9;d[i]=1e9;n++};
 const pk=M.pk||(M.pk=[]);pk.length=0;const cx=M.cx,f=M.sc/dp;
 for(const B of M.bars){const b=B.b,a=M.art.get(B.key);if(!a||!a.u)continue;if(!b._gmc)gmcHdTake(b);const u=b._u;
  if(b._gk!==b._gh||b._gk2!==b._gv){b._gk=b._gh;b._gk2=b._gv;chg=true}if(u){const pk2=u._gp+(u._gov?'r':'');if(u._gk!==pk2){u._gk=pk2;chg=true}}
  const ya=B.ya+sh,yb=B.yb+sh;if(yb<0||ya>chd)continue;const x0=B.x0-cx,x1=B.x1-cx;
  const p=b._gh==null?0:parseFloat(b._gh)/100;if(p>0)put(x0,ya,x1,yb,yb-p*(yb-ya),ya+(b._gv||0)*M.sc,B.al,0,a.u[0],a.u[1],a.u[2],a.u[3],0,0,0,0);
  if(u&&u._gp){const y0=parseFloat(u._gp)/100*B.h0,q=Math.round(y0*dp),q2=Math.max(q+1,Math.round((y0+1.5)*dp));pk.push(x0,yb-q2*f,x1,yb-q*f,u._gov?GMC_RED:GMC_WH,B.al)}}
 for(let j=0;j<pk.length;j+=6){const c=pk[j+4],al=c[3]*pk[j+5];put(pk[j],pk[j+1],pk[j+2],pk[j+3],0,0,1,1,0,0,0,0,c[0]*al,c[1]*al,c[2]*al,al)}
 if(!chg)return;M.dirty=false;M.draws++;gl.viewport(0,0,M.aw,M.ah);gl.clearColor(0,0,0,0);gl.clear(gl.COLOR_BUFFER_BIT);if(!n)return;gl.useProgram(M.pr);gl.bindVertexArray(M.vao);gl.bindBuffer(gl.ARRAY_BUFFER,M.buf);
 gl.bufferData(gl.ARRAY_BUFFER,d.subarray(0,n*18),gl.DYNAMIC_DRAW);gl.uniform2f(M.uS,M.aw,M.ah);gl.bindTexture(gl.TEXTURE_2D,M.tex);gl.drawArraysInstanced(gl.TRIANGLE_STRIP,0,4,n)}
{const _h=pr3Hb;pr3Hb=function(b,hs){b._gh=hs;if(b._gmc)return;return _h.apply(this,arguments)}}
{const _p=pr3HPk;pr3HPk=function(u,ps,b){u._gp=ps;if(b){u._gov=b._pv>=-.1;if(b._gmc){if(!u._gmH){u._gmH=1;u.classList.add('gmcH')}return}}return _p.apply(this,arguments)}}
{const _f=frame0;frame0=function(now){const f0=FRN,r=_f.apply(this,arguments);if(FRN!==f0&&(GMCH.on||UI.gmcHd!==false))try{const t0=performance.now();gmcHdFrame();GMCH.t+=performance.now()-t0;GMCH.f++}catch(e){GMCH.fails++;GMCH.err=String(e);console.warn('GMC header meters',e);try{gmcHdOff()}catch(e2){}}return r};try{Object.defineProperty(frame0,'name',{value:'frame0'})}catch(e){}}
{const _g=renderHeaders;renderHeaders=function(){const r=_g.apply(this,arguments);GMCH.geoDirty=true;return r}}
window.GMC_HOOKS.hd=()=>({ms:+(GMCH.t/Math.max(1,GMCH.f)).toFixed(3),f:GMCH.f,tg:+GMCH.tg.toFixed(1),ng:GMCH.ng,td:+GMCH.td.toFixed(1),on:GMCH.on,bars:GMCH.bars.length,looks:GMCH.art.size,draws:GMCH.draws,fails:GMCH.fails,err:GMCH.err,taken:GMCH.bars.filter(B=>B.b._gmc).length,cw:GMCH.aw,ch:GMCH.ah});
/* ---- task GMC 4: layout containment on the Mixer strips (contain:layout style). A strip's text or size change no longer re-lays out
   the whole Mixer; opening the Mixer (heavy song, headless) 254 -> 213 ms. Not on the track header rows: their value read-outs (z-index 6)
   reach past the row and would slide under the next row. Off: UI.gmcCt=false (reload). */
if(UI.gmcCt!==false){const st=document.createElement('style');st.id='gmcCt';st.textContent='.mxs>.mx{contain:layout style}';document.head.appendChild(st)}
/* ===== end of task GMC ===== */
