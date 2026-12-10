/* ===== task MXG (10 Dec, Ilja: "The mixer is still not following the transparency settings and also not the frosting settings. And the
   frame rate is way too low on the mixer.") =====
   The Mixer's own frost (section 19) now follows the Glass settings like every other window: Transparency sets how much of the song view
   shows through (0 = the solid window colour, as a window's rgba(--gtr2, --ga) background), Frosting sets the blur (Light, Regular, Heavy:
   every one frosted, details unreadable). Frame rate: the old draw read the size of the Mixer and the song view on every redraw (about 30
   a second while playing), which made the browser lay out the whole page in the middle of a frame (~100 ms of page work a second
   headless). The sizes are now kept and read again only when something moved or resized (ResizeObserver, window resize, the window's own
   position), so a redraw is only the small picture. With Transparency at 0 nothing behind is copied at all. UI.mxgOn=false = section 19. */
const MXG={R:null,A:null,dirty:true,bg:'',ro:null,ka:'',n:0,ms:0};
const MXG_SIG={light:6,regular:10,heavy:16};/* blur sigma in CSS px per Frosting */
function mxgT(){try{if(fxLevel()==='zero')return 0}catch(e){}return Math.max(0,Math.min(1,(UI.trans??100)/100))}
function mxgSig(){let b='light';try{b=gleBlur()}catch(e){}return MXG_SIG[b]||MXG_SIG.light}
function mxgDirty(){MXG.dirty=true;PR3F.t=0}
function mxgWatch(w){if(MXG.ro||typeof ResizeObserver!=='function')return;try{MXG.ro=new ResizeObserver(mxgDirty);MXG.ro.observe(w);MXG.ro.observe(arr);
  addEventListener('resize',mxgDirty);addEventListener('scroll',mxgDirty,true)}catch(e){}}
{const _d=pr3FrDraw;pr3FrDraw=function(){if(UI.mxgOn===false)return _d.apply(this,arguments);const w=document.getElementById('mixWin');
  if(!w||w.hidden||!pr3FrOn())return _d.apply(this,arguments);const t0=performance.now();
  let c=PR3F.cv;if(!c||c.parentElement!==w){c=PR3F.cv||document.createElement('canvas');c.className='pr3Fr';c.setAttribute('aria-hidden','true');PR3F.cv=c;PR3F.g=null;w.prepend(c);MXG.dirty=true}
  if(!w.classList.contains('pr3fr'))w.classList.add('pr3fr');mxgWatch(w);
  const st=w.style,ka=st.left+'|'+st.top+'|'+st.width+'|'+st.height+'|'+st.transform+'|'+ZOOM;if(ka!==MXG.ka){MXG.ka=ka;MXG.dirty=true}
  if(MXG.dirty||!MXG.R){MXG.dirty=false;MXG.R=w.getBoundingClientRect();MXG.A=arr.getBoundingClientRect();
    try{MXG.bg=(getComputedStyle(document.documentElement).getPropertyValue('--gtr2')||'18,19,24').trim()}catch(e){MXG.bg='18,19,24'}}
  const R=MXG.R,A=MXG.A;if(R.width<20||R.height<20)return;const W=Math.max(8,Math.round(R.width/3/ZOOM)),H=Math.max(8,Math.round(R.height/3/ZOOM));
  if(c.width!==W||c.height!==H){c.width=W;c.height=H;PR3F.g=null}const g=PR3F.g||(PR3F.g=c.getContext('2d',{alpha:false}));
  const t=mxgT();{/* the strips follow Transparency too: the same see-through amount as a window (rgba(--gtr2, 1 - Transparency)) */const v=(1-t*.85).toFixed(3);if(MXG.sa!==v){MXG.sa=v;w.style.setProperty('--mxga',v)}}
  g.setTransform(1,0,0,1,0,0);g.filter='none';g.globalAlpha=1;g.fillStyle='rgb('+(MXG.bg||'18,19,24')+')';g.fillRect(0,0,W,H);
  if(t>.005)try{if(A.width>4&&arr.width>4){const sx=W/R.width,sy=H/R.height,m=1.06,cx=W/2,cy=H/2,kx=arr.width/A.width,ky=arr.height/A.height;
    const x0=Math.max(A.left,R.left),y0=Math.max(A.top,R.top),x1=Math.min(A.right,R.right),y1=Math.min(A.bottom,R.bottom);
    if(x1>x0&&y1>y0){/* blur in canvas px: the canvas is 1/3 of the window's CSS size */const s=mxgSig()/3;g.filter='blur('+s.toFixed(2)+'px)';g.globalAlpha=t;
      const dx=cx+((x0-R.left)*sx-cx)*m,dy=cy+((y0-R.top)*sy-cy)*m;
      g.drawImage(arr,(x0-A.left)*kx,(y0-A.top)*ky,(x1-x0)*kx,(y1-y0)*ky,dx,dy,(x1-x0)*sx*m,(y1-y0)*sy*m);g.filter='none';g.globalAlpha=1}}}catch(e){}
  let gr=g.createLinearGradient(0,0,0,H);gr.addColorStop(0,'rgba(255,255,255,.16)');gr.addColorStop(.06,'rgba(255,255,255,.05)');gr.addColorStop(.5,'rgba(255,255,255,0)');gr.addColorStop(1,'rgba(0,0,0,.22)');g.fillStyle=gr;g.fillRect(0,0,W,H);
  gr=g.createLinearGradient(0,0,W,0);gr.addColorStop(0,'rgba(255,255,255,.07)');gr.addColorStop(.03,'rgba(255,255,255,0)');gr.addColorStop(.97,'rgba(255,255,255,0)');gr.addColorStop(1,'rgba(255,255,255,.07)');g.fillStyle=gr;g.fillRect(0,0,W,H);
  MXG.n++;MXG.ms+=performance.now()-t0}}
/* solid (Transparency 0): nothing behind shows, so no redraws while playing; redraw at once on a settings change */
{const _l=pr3FrLoop;pr3FrLoop=function(now){if(UI.mxgOn!==false&&mxgT()<=.005&&PR3F.cv&&PR3F.cv.isConnected&&!MXG.dirty&&PR3F.t>0){
    pr3FrRaf=requestAnimationFrame(pr3FrLoop);const w=document.getElementById('mixWin');if(w&&!w.hidden){const st=w.style,ka=st.left+'|'+st.top+'|'+st.width+'|'+st.height+'|'+st.transform+'|'+ZOOM;if(ka===MXG.ka)return}
    cancelAnimationFrame(pr3FrRaf)}return _l.apply(this,arguments)}}
{const _a=gleApply;gleApply=function(){const r=_a.apply(this,arguments);try{mxgDirty()}catch(e){}return r}}
{const _t=applyTrans;applyTrans=function(){const r=_t.apply(this,arguments);try{mxgDirty()}catch(e){}return r}}
{const _s=applyScale;applyScale=function(){const r=_s.apply(this,arguments);try{mxgDirty()}catch(e){}return r}}
try{if(typeof tmApply==='function'){const _m=tmApply;tmApply=function(){const r=_m.apply(this,arguments);try{mxgDirty()}catch(e){}return r}}}catch(e){}
/* Dark tint (Ilja 10 Dec: "have the frosting blur effect actually be darker without lowering the transparency ... a dark tinted look, and we
   still can see all the shapes in the background"): Settings > Glass > Dark tint darkens the frosted picture itself (a brightness filter on the
   glass canvases, done by the graphics card), so the shapes behind stay as visible as before, only darker. 0 % = as before. UI.gDark. */
/* at 0 % there is no filter at all (a filter, even a neutral one, gives each canvas its own drawing pass) */
function mxgDk(){const v=Math.max(0,Math.min(90,+(UI.gDark??0)||0));let s=document.getElementById('mxgDkCss');if(!s){s=document.createElement('style');s.id='mxgDkCss';document.head.appendChild(s)}
  const t=v>0?'html body #glassCv,html body .glfCv,html body .dvgCv,html body #mixWin>canvas.pr3Fr{filter:brightness('+(1-v/100).toFixed(3)+')}':'';if(s.textContent!==t)s.textContent=t;return v}
try{mxgDk();const el=document.getElementById('setGDark'),o=document.getElementById('setGDarkO');if(el){const sy=()=>{el.value=UI.gDark??0;if(o)o.textContent=(UI.gDark??0)+'%'};sy();
  el.oninput=e=>{UI.gDark=+e.target.value;mxgDk();sy();try{saveUI()}catch(_){}};{const _s=syncLook;syncLook=function(){const r=_s.apply(this,arguments);try{sy()}catch(_){}return r}}}}catch(e){}
(function mxgCss(){const s=document.createElement('style');s.id='mxgCss';s.textContent='html body #mixWin.pr3fr .mx[data-id]:not(.sel):not(.master){background-color:rgba(23,25,29,var(--mxga,1))!important}';document.head.appendChild(s)})();
window.MXG_HOOKS={st:MXG,dirty:mxgDirty,sig:MXG_SIG,dk:mxgDk};
/* ===== end task MXG ===== */
