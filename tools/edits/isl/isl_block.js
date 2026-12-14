/* ===== task ISL (Ilja, 14 Dec 2026): the interface size reacts live =====
   "I want it to react faster. I'd rather have it live resizing if it's possible." A real size change is one zoom value on the whole
   page: the browser restyles and lays out every element (measured 290 to 770 ms of work headless, v1.469), so it cannot run per frame.
   Stretch, then snap (Ilja's pick "A now, B next"; round 2 after his 15 Dec 00:26 test: "not resizing live when you're sliding around",
   "better that it instantly reacts when you let go"):
   - While the Interface size slider moves, the finished picture is scaled by the compositor (one transform on body, no layout), so the
     whole interface follows the hand every frame.
   - The Settings window goes see-through while the slider is held: only the Interface size card stays, at its place under the pointer,
     so the growing interface behind is what you look at (visibility, set once at the start and once at the end, no per-frame work).
   - The real resize runs once, when the slider is let go. No resize in mid-drag any more (it froze the drag for a moment).
   No loop: one frame request per slider move, nothing when idle. ISL.ms = how long the last real resize took until the next picture
   (also in the performance report). UI.islX=false = the old behaviour (resize on release only, no stretch). */
const ISL={a:false,zr:1,k:1,raf:0,ms:0,n:0,card:null,
 on(){return UI.islX!==false},
 win(){return document.getElementById('set')},
 same(a,b){return Math.abs(a-b)<1e-4},
 /* one fixed picture while the slider is held: without it the browser redraws everything sharp at every step */
 hold(on){document.body.style.willChange=on?'transform':''},
 begin(){ISL.a=true;ISL.zr=ZOOM;const b=document.body.style,w=ISL.win(),i=document.getElementById('setScale');b.transformOrigin='0 0';ISL.hold(true);
  ISL.card=i&&(i.closest('.sbox')||i.closest('.scalecard')||i.parentElement);if(ISL.card)ISL.card.classList.add('islCard');
  if(w){w.style.transformOrigin='0 0';w.classList.add('islDrag')}},
 paint(){ISL.raf=0;if(!ISL.a)return;const s=ISL.k/ISL.zr,one=ISL.same(s,1),w=ISL.win();
  document.body.style.transform=one?'':'scale('+s+')';if(w)w.style.transform=one?'':'scale('+(1/s)+')'},
 input(){if(!ISL.on())return;const i=document.getElementById('setScale');if(!i)return;ISL.k=(+i.value||100)/100;if(!ISL.a)ISL.begin();
  if(!ISL.raf)ISL.raf=requestAnimationFrame(ISL.paint)},
 /* the real resize; the stretch is dropped in the same step, so the picture does not jump twice */
 real(){const t0=performance.now(),w=ISL.win();document.body.style.transform='';if(w)w.style.transform='';applyScale();ISL.zr=ZOOM;ISL.n++;
  requestAnimationFrame(()=>setTimeout(()=>{ISL.ms=Math.round(performance.now()-t0)},0))},
 end(){if(ISL.raf){cancelAnimationFrame(ISL.raf);ISL.raf=0}const b=document.body.style,w=ISL.win(),was=ISL.a;ISL.a=false;
  if(!was||!ISL.same(ISL.k,ISL.zr)||!ISL.same((UI.scale??100)/100,ZOOM))ISL.real();
  b.transform='';b.transformOrigin='';ISL.hold(false);if(w){w.style.transform='';w.style.transformOrigin='';w.classList.remove('islDrag')}
  if(ISL.card){ISL.card.classList.remove('islCard');ISL.card=null}},
 txt(){return 'Interface size (task ISL): '+(ISL.n?'last real resize took '+ISL.ms+' ms until the next picture ('+ISL.n+' since the app started), size '+(UI.scale??100)+' %':'not changed since the app started')+(ISL.on()?'':' (live stretch off)')},
 init(){const i=document.getElementById('setScale');if(!i)return;i.addEventListener('input',ISL.input);
  i.onchange=()=>{UI.scaleAuto=UI.scale===lfAutoScale();saveUI();if(ISL.on()){ISL.k=(UI.scale??100)/100;ISL.end()}else applyScale()};
  addEventListener('blur',()=>{if(ISL.a){ISL.k=(UI.scale??100)/100;ISL.end()}})}};
{const st=document.createElement('style');st.id='islCss';st.textContent=
 '#set.islDrag{background:none!important}#set.islDrag .setw{visibility:hidden}'+
 '#set.islDrag .islCard{visibility:visible}'+
 '';document.head.appendChild(st)}
try{ISL.init()}catch(e){console.error('ISL',e)}
/* ===== end task ISL ===== */
