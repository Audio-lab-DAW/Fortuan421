/* ===== task MSS (Ilja, 16 Dec 2026 21:38): the Master strip's stereoscope is the bottom-left one, copied =====
   Ilja: the big stereoscope bottom left (Map strip) is perfectly smooth, the one on the Mixer's Master lagged, "make sure it comes from the
   same rendering in the background, they can be just copied and identical". The Master's square was drawn by drawMixer with its own dots
   (inoField), at the Mixer's reduced picture rate (every 2nd/4th frame, MXO 25 ms, XLT 30/64 ms, Latency caps). Now:
   - every time the bottom-left stereoscope draws (ANZD.stereo for the master in the Map strip's loop, same frame, same rate), its picture is
     copied with one drawImage into the Master picture's square (canvas.mxv data-id=master, its own canvas since task MPD);
   - drawMixer still draws PHASE / BALANCE / WIDTH / PHASE HISTORY under it, skips its own master dots, and puts the last copy back after it
     clears the canvas, so the two never fight;
   - when the bottom-left stereoscope is not on screen, the same renderer (ANZD.stereo, Map strip settings) draws the master once in that
     same loop into one small picture that is copied the same way. No new loop or timer.
   UI.mssOff=true = the old Master dots. MSS_HOOKS.stat() for tests. ===== */
const MSS={cv:null,src:null,t:0,ot:0,M:{},oc:null,n:{map:0,copy:0,own:0,re:0,skipDots:0},act:-1e9};
function mssCv(){let c=MSS.cv;if(c&&c.isConnected)return c;c=MSS.cv=document.querySelector('#mixWin .mx.master canvas.mxv');return c}
/* the Master picture shows the stereoscope right now */
function mssOn(){if(UI.mssOff===true||UI.mpdOwn===false)return null;const w=document.getElementById('mixWin');if(!w||w.hidden)return null;const c=mssCv();if(!c||c._tgh||c.dataset.hk)return null;
  let v;try{v=c.dataset.v||w9VOf('master')}catch(e){return null}return v==='stereo'?c:null}
function mssCopy(src,c){if(!src||!src.width||!src.height)return;c=c||mssOn();if(!c)return;const{g,w:W,h:H}=fit(c);if(W<8||H<8)return;
  const S0=Math.min(W,H),sx=(W-S0)/2,sw=src.width,sh=src.height,s=Math.min(sw,sh);
  g.fillStyle='#050608';g.fillRect(sx,0,S0,S0);g.drawImage(src,(sw-s)/2,(sh-s)/2,s,s,sx,0,S0,S0);g.strokeStyle='rgba(255,255,255,.05)';g.lineWidth=1;g.strokeRect(sx+.5,.5,S0-1,S0-1)}
/* 1. the bottom-left stereoscope (and the stand-in below) hand each new picture over the moment it is drawn */
{const _s=ANZD.stereo;ANZD.stereo=function(ov,M,g,w,h,st){const r=_s.apply(this,arguments);try{if(st&&st.lfMv&&st.k==='master'){if(!st.mss){MSS.n.map++;MSS.src=g.canvas;MSS.t=st.now||performance.now()}else MSS.src=g.canvas;const c=mssOn();if(c){mssCopy(g.canvas,c);MSS.n.copy++}}}catch(e){if(!MSS.err){MSS.err=1;console.error('task MSS',e)}}return r}}
/* 2. drawMixer: no own master dots while the copy is on; after it cleared the canvas, the last copy goes back at once */
{const _f=inoField;inoField=function(cv){if(cv&&cv===MSS.cv&&MSS.src&&mssOn()){MSS.n.skipDots++;return}return _f.apply(this,arguments)}}
{const _d=drawMixer;drawMixer=function(){const r=_d.apply(this,arguments);try{if(MSS.src){const c=mssOn();if(c){mssCopy(MSS.src,c);MSS.n.re++}}}catch(e){}return r};try{Object.defineProperty(drawMixer,'name',{value:'drawMixer'})}catch(e){}if(window.drawMixer===_d)window.drawMixer=drawMixer}
/* 3. stand-in: the Map strip's stereoscope is hidden (strip closed or no stereo module): draw the master with the same renderer in the Map
   strip's own loop, about every 33 ms like the strip itself */
/* the Map strip's stereoscope is on screen (checked 4 times a second; its size comes from the strip's own layout) */
function mssMap(now){if(now-(MSS.mk||0)<250)return MSS.mv;MSS.mk=now;let v=false;try{const e=LFMV.on&&LFMV.el&&LFMV.el.querySelector('.anzb>[data-m="stereo"]');v=!!e&&e.offsetWidth>=6&&e.offsetHeight>=6}catch(e){}return MSS.mv=v}
function mssOwn(now){if(document.hidden)return;if(mssMap(now)&&now-MSS.t<600)return;const c=mssOn();if(!c)return;if(now-MSS.ot<30)return;
  const dt=Math.min(.1,MSS.ot?(now-MSS.ot)/1000:.033);MSS.ot=now;const pair=anzPair('master');let sig=false;if(pair&&ctx&&ctx.state==='running'&&(mtrPeak(pair[0])>1e-4||mtrPeak(pair[1])>1e-4))sig=true;if(sig)MSS.act=now;
  const active=now-MSS.act<1800;if(!active&&MSS.idle&&now-MSS.idle<300)return;MSS.idle=active?0:now;
  const r=fitRect(c),z=ZOOM||1,S0=Math.max(8,Math.round(Math.min(r.width,r.height)/z)),d=window.devicePixelRatio||1,px=Math.max(8,Math.round(S0*d));
  let o=MSS.oc;if(!o){o=MSS.oc=document.createElement('canvas')}if(o.width!==px||o.height!==px){o.width=o.height=px;MSS.M={}}const g=o.getContext('2d');g.setTransform(d,0,0,d,0,0);
  if(!MSS.M.w){MSS.M.w=S0;MSS.M.h=S0}
  const st={now,dt,active,sig,cm:'heat',col:spoCol('master'),k:'master',pair,solid:false,micro:S0<120,lfMv:1,mss:1,noHeat:!lfTk('stereo','heat'),noGrid:!lfTk('stereo','grid'),noNums:!lfTk('stereo','nums')};
  ANZD.stereo(null,MSS.M,g,S0,S0,st);MSS.n.own++}
{const _l=lfMvTick;lfMvTick=function(now){const r=_l.apply(this,arguments);try{if(typeof now==='number')mssOwn(now)}catch(e){if(!MSS.err2){MSS.err2=1;console.error('task MSS',e)}}return r};try{Object.defineProperty(lfMvTick,'name',{value:'lfMvTick'})}catch(e){}}
window.MSS_HOOKS={stat:()=>({on:!!mssOn(),src:MSS.src===MSS.oc?'own':MSS.src?'map':null,age:MSS.t?Math.round(performance.now()-MSS.t):null,...MSS.n})};
/* ===== end of task MSS ===== */
