/* ===== task ISL (Ilja, 14 Dec 2026): the interface size reacts live =====
   "I want it to react faster. I'd rather have it live resizing if it's possible." A real size change is one zoom value on the whole
   page: the browser restyles and lays out every element (measured 290 to 770 ms of work headless, v1.469), so it cannot run per frame.
   Stage 1 of the plan Ilja picked ("A now, B next"): stretch, then snap.
   - While the Interface size slider moves, the finished picture is scaled by the compositor (one transform on body, no layout),
     so the interface follows the hand every frame, slightly soft.
   - When the hand rests (ISL.REST ms) or lets go, the real resize runs once and everything is sharp again. While the song plays
     the real resize waits for the release: a freeze longer than the 0.15 s note look-ahead could make playback skip.
   - The Settings window keeps its place and size under the pointer until the release (counter transform, and after a resize in
     mid-drag its own zoom), so the slider never runs away from the hand.
   No loop: one frame request per slider move, one timer while the slider is held, nothing when idle. ISL.ms = how long the last real
   resize took until the next picture (also in the performance report). UI.islX=false = the old behaviour (resize on release only). */
const ISL={REST:200,a:false,z0:1,zr:1,k:1,t:0,raf:0,ms:0,n:0,
 on(){return UI.islX!==false},
 win(){return document.getElementById('set')},
 /* one fixed picture while the slider is held: without it the browser redraws everything sharp at every step */
 hold(on){document.body.style.willChange=on?'transform':''},
 same(a,b){return Math.abs(a-b)<1e-4},
 begin(){ISL.a=true;ISL.z0=ISL.zr=ZOOM;const b=document.body.style,w=ISL.win();b.transformOrigin='0 0';ISL.hold(true);if(w)w.style.transformOrigin='0 0'},
 paint(){ISL.raf=0;if(!ISL.a)return;const s=ISL.k/ISL.zr,one=ISL.same(s,1),w=ISL.win();
  document.body.style.transform=one?'':'scale('+s+')';if(w)w.style.transform=one?'':'scale('+(1/s)+')'},
 input(){if(!ISL.on())return;const i=document.getElementById('setScale');if(!i)return;ISL.k=(+i.value||100)/100;if(!ISL.a)ISL.begin();
  if(!ISL.raf)ISL.raf=requestAnimationFrame(ISL.paint);clearTimeout(ISL.t);ISL.t=setTimeout(ISL.rest,ISL.REST)},
 /* the real resize; the stretch is dropped in the same step, so the picture does not jump twice */
 real(){const t0=performance.now(),w=ISL.win();document.body.style.transform='';if(w)w.style.transform='';applyScale();ISL.zr=ZOOM;ISL.n++;
  requestAnimationFrame(()=>setTimeout(()=>{ISL.ms=Math.round(performance.now()-t0)},0))},
 rest(){if(!ISL.a||ISL.same(ISL.k,ISL.zr))return;if(typeof play==='object'&&play&&play.on)return;
  ISL.real();const w=ISL.win();if(w)w.style.zoom=ISL.same(ISL.z0,ISL.zr)?'':String(ISL.z0/ISL.zr)},
 end(){clearTimeout(ISL.t);if(ISL.raf){cancelAnimationFrame(ISL.raf);ISL.raf=0}const b=document.body.style,w=ISL.win(),was=ISL.a;ISL.a=false;
  if(!was||!ISL.same(ISL.k,ISL.zr)||!ISL.same((UI.scale??100)/100,ZOOM))ISL.real();
  b.transform='';b.transformOrigin='';ISL.hold(false);if(w){w.style.transform='';w.style.transformOrigin='';w.style.zoom=''}},
 txt(){return 'Interface size (task ISL): '+(ISL.n?'last real resize took '+ISL.ms+' ms until the next picture ('+ISL.n+' since the app started), size '+(UI.scale??100)+' %':'not changed since the app started')+(ISL.on()?'':' (live stretch off)')},
 init(){const i=document.getElementById('setScale');if(!i)return;i.addEventListener('input',ISL.input);
  i.onchange=()=>{UI.scaleAuto=UI.scale===lfAutoScale();saveUI();if(ISL.on()){ISL.k=(UI.scale??100)/100;ISL.end()}else applyScale()};
  addEventListener('blur',()=>{if(ISL.a){ISL.k=(UI.scale??100)/100;ISL.end()}})}};
try{ISL.init()}catch(e){console.error('ISL',e)}
/* ===== end task ISL ===== */
